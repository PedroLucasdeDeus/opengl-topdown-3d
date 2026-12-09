/* render.c - camera, iluminacao e desenho da cena 3D (a interface 2D esta no ui.c). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

/* Convencoes: o plano do jogo usa Vec2.x = X e Vec2.y = Z do OpenGL; a altura e o eixo Y. A
 * celula (x, z) ocupa [x, x+1] em X e [z, z+1] em Z. Os angulos do jogo estao em radianos
 * (0 = +x, crescendo de +x para +z); o glRotatef usa graus e, em torno de Y, leva +x para
 * (cos, 0, -sen): por isso aparecem "-angulo" e "90 - angulo" ao girar os desenhos. */

/* Camera inclinada que segue o jogador: fica CAM_HEIGHT acima e CAM_BACK atras do ponto que
 * olha, ou seja, ~27 graus fora da vertical (atan 7/14). */
#define CAM_HEIGHT 14.0f
#define CAM_BACK    7.0f
#define CAM_LOOK_DIST   5.0f   /* Shift ou Q: quanto a camera avanca (celulas) com o mouse na borda */
#define CAM_LOOK_SMOOTH 0.12f  /* fracao do caminho que a camera anda por quadro (suaviza) */

static GLdouble mvMatrix[16], projMatrix[16];
static GLint    viewport[4];

void render_init(void)
{
    anim_init();                      /* modelos e animacoes dos personagens (glm) */
    ui_init();                        /* spritesheet da interface (ui.c) */
    glClearColor(0.05f, 0.04f, 0.09f, 1.0f);
    glEnable(GL_DEPTH_TEST);          /* visibilidade: z-buffer (teste de profundidade) */
    glEnable(GL_CULL_FACE);           /* visibilidade: back-face culling */
    glCullFace(GL_BACK);
    glShadeModel(GL_SMOOTH);          /* sombreamento suave (Gouraud): cor por vertice, interpolada no triangulo */

    glEnable(GL_LIGHTING);            /* luz do pipeline fixo: ambiente + difusa, calculada por vertice */
    glEnable(GL_LIGHT0);              /* principal (branca, sobre o jogador) */
    glEnable(GL_LIGHT1);              /* realce neon (magenta, fraca) */
    glEnable(GL_COLOR_MATERIAL);      /* o glColor passa a ser a cor do material (ambiente e difusa) */
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);           /* glScalef deforma as normais; renormalizar mantem a luz certa */

    GLfloat ambient[] = { 0.28f, 0.25f, 0.34f, 1.0f };   /* mais claro: as texturas aparecem */
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambient);
}

/* Projecao em perspectiva (matriz projection) e posicao da camera (gluLookAt, na modelview); roda a
 * cada quadro, antes de desenhar a cena. */
static void set_camera(void)
{
    int w = glutGet(GLUT_WINDOW_WIDTH), h = glutGet(GLUT_WINDOW_HEIGHT);
    if (h == 0) h = 1;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / h, 0.1, 100.0);   /* campo de visao vertical, proporcao, planos proximo e distante */

    /* Shift: a camera avanca para onde o mouse aponta. O deslocamento sai da posicao do
     * mouse na TELA (-1 a 1 do centro as bordas), e nao do ponto no chao: assim ele nao
     * se realimenta quando a camera anda. Ao soltar, volta suave para o jogador. */
    {
        static float offX = 0, offZ = 0;   /* deslocamento atual da camera (celulas); static: dura entre quadros */
        float tx = 0, tz = 0, cx, cz;      /* tx, tz: deslocamento alvo; cx, cz: ponto que a camera olha */
        /* Shift, ou Q (o GLUT do macOS nao entrega o Shift; Q funciona em todo sistema) */
        if ((g.input.look || g.input.keys['q']) && g.state == STATE_PLAYING) {
            tx = (g.input.mouseX - w * 0.5f) / (w * 0.5f);
            tz = (g.input.mouseY - h * 0.5f) / (h * 0.5f);   /* mouse para baixo = +z (para a camera) */
            if (tx < -1) tx = -1;
            if (tx >  1) tx =  1;
            if (tz < -1) tz = -1;
            if (tz >  1) tz =  1;
            tx *= CAM_LOOK_DIST;
            tz *= CAM_LOOK_DIST;
        }
        offX += (tx - offX) * CAM_LOOK_SMOOTH;   /* anda uma fracao do que falta: freia ao chegar no alvo */
        offZ += (tz - offZ) * CAM_LOOK_SMOOTH;
        cx = g.player.pos.x + offX;
        cz = g.player.pos.y + offZ;

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        gluLookAt(cx, CAM_HEIGHT, cz + CAM_BACK,     /* olho */
                  cx, 0.0,        cz,                /* ponto olhado, no chao */
                  0.0, 1.0, 0.0);                    /* "para cima" da imagem = eixo Y */
    }

    /* guarda as matrizes: o gluUnProject (screen_to_world) precisa inverter exatamente esta projecao */
    glGetDoublev(GL_MODELVIEW_MATRIX, mvMatrix);
    glGetDoublev(GL_PROJECTION_MATRIX, projMatrix);
    glGetIntegerv(GL_VIEWPORT, viewport);
}

/* ---------- texturas ----------
 * O texture.c le o .tga; aqui a imagem vira textura do OpenGL (com mipmaps, repetindo nas bordas).
 * 'pixelado' = 1 amplia sem suavizar (pisos e paredes ficam com cara de pixel, como o low poly);
 * 0 suaviza (a porta, cujo atlas e reduzido). Cada arquivo e lido uma vez. */
#define TEX_CACHE 24   /* o piso pede a textura de cada celula a cada quadro; o cache evita reler o arquivo */
typedef struct { const char *path; GLuint id; } TexSlot;
static TexSlot texSlots[TEX_CACHE];

static GLuint get_texture(const char *path, int pixelado)
{
    int i;
    TexImage img;
    GLuint id;
    for (i = 0; i < TEX_CACHE && texSlots[i].path; i++)      /* ja carregada? devolve a mesma */
        if (strcmp(texSlots[i].path, path) == 0) return texSlots[i].id;
    if (i == TEX_CACHE) return 0;                            /* cache cheio: desenha sem textura */
    /* guarda o ponteiro (nao copia: o texto vem de tabelas e literais). Registrar antes de ler
     * evita tentar de novo a cada quadro se o arquivo faltar. */
    texSlots[i].path = path;
    if (!tga_load(path, &img)) {
        fprintf(stderr, "textura: nao abriu %s\n", path);
        return 0;
    }
    glGenTextures(1, &id);                    /* cria o objeto de textura e o torna o atual */
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);   /* coordenada > 1 repete a imagem */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);   /* textura distante: usa o mipmap, sem cintilar */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, pixelado ? GL_NEAREST : GL_LINEAR);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, img.w, img.h, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba);   /* envia e gera as versoes reduzidas pela metade */
    texSlots[i].id = id;
    return id;
}

/* A textura do piso e clara e acinzentada; a cor da tabela a escurece. Este fator a clareia de volta. */
#define FLOOR_TINT 1.5f

/* Piso: cada celula leva a textura do seu tipo (FloorInfo.texture), girada por um sorteio fixo da
 * celula para a repeticao nao aparecer, e multiplicada pela cor da tabela (alternando colorA e
 * colorB, o xadrez de antes): a mesma textura vira madeira escura, azulejo azul etc. */
static void draw_floor(void)
{
    /* cantos do quadrado unitario, na ordem em que a face fica voltada para cima (culling) */
    static const float U[4] = { 0, 0, 1, 1 }, V[4] = { 0, 1, 1, 0 };
    int x, z;
    GLuint bound = 0;                 /* textura ativa: so troca quando muda o tipo de piso */
    glNormal3f(0, 1, 0);              /* piso plano: a normal aponta para cima em todas as celulas */
    for (z = 0; z < g.level.h; z++) {
        for (x = 0; x < g.level.w; x++) {
            const FloorInfo *fl;
            GLuint tex;
            const float *col;
            int k, rot;
            if (g.level.tiles[z][x] == TILE_WALL || g.level.tiles[z][x] == TILE_VOID ||
                g.level.tiles[z][x] == TILE_WINDOW) continue;
            fl = floor_info(g.level.floorKind[z][x]);
            col = ((x + z) & 1) ? fl->colorA : fl->colorB;       /* alterna as duas cores da tabela (xadrez sutil) */
            tex = fl->texture ? get_texture(fl->texture, 1) : 0;
            if (tex != bound) {
                if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); }
                else     glDisable(GL_TEXTURE_2D);
                bound = tex;
            }
            glColor3f(col[0] * FLOOR_TINT, col[1] * FLOOR_TINT, col[2] * FLOOR_TINT);
            /* hash de x e z (primos grandes + xor): numero 0..3 fixo por celula, sem sorteio a cada quadro */
            rot = (int)((((unsigned)x * 73856093u) ^ ((unsigned)z * 19349663u)) >> 4) & 3;
            glBegin(GL_QUADS);
            /* mapeamento de textura: vertice no canto k, coordenada (u,v) do canto k + rot (gira a imagem de 90 em 90) */
            for (k = 0; k < 4; k++) {
                int q = (k + rot) & 3;
                glTexCoord2f(U[q], V[q]);
                glVertex3f((float)x + U[k], 0, (float)z + V[k]);
            }
            glEnd();
        }
    }
    glDisable(GL_TEXTURE_2D);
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

/* Paredes: textura de tijolo nos lados que dao para o interior, tampo liso mais escuro. A cor de
 * cada parede vem do piso da celula vizinha (cozinha azulejo, quarto carpete...), entao cada
 * ambiente tem a sua cor de parede em vez de um roxo so. */
#define WALL_HEIGHT 1.6f

/* Cor (RGB em out) da parede: a do primeiro piso vizinho (4 direcoes), misturada 65/35 com cinza
 * e clareada (x1,55) para compensar a multiplicacao pela textura e pela luz. */
static void wall_tint(int x, int z, float out[3])
{
    static const int DX[4] = { 1, -1, 0, 0 }, DZ[4] = { 0, 0, 1, -1 };   /* vizinhos: +x, -x, +z, -z */
    int d, c;
    out[0] = 0.45f; out[1] = 0.30f; out[2] = 0.70f;              /* sem vizinho de piso: roxo de antes */
    for (d = 0; d < 4; d++) {
        int nx = x + DX[d], nz = z + DZ[d];
        const FloorInfo *fl;
        if (nx < 0 || nz < 0 || nx >= g.level.w || nz >= g.level.h) continue;
        if (g.level.tiles[nz][nx] == TILE_WALL || g.level.tiles[nz][nx] == TILE_VOID ||
            g.level.tiles[nz][nx] == TILE_WINDOW) continue;
        fl = floor_info(g.level.floorKind[nz][nx]);
        for (c = 0; c < 3; c++) {                                /* mistura a cor do piso com cinza e clareia */
            float v = (fl->colorA[c] * 0.65f + 0.50f * 0.35f) * 1.55f;
            out[c] = v > 1.0f ? 1.0f : v;
        }
        return;
    }
}

/* Um lado da parede, de y0 a y1: d = 0 (+x), 1 (-x), 2 (+z), 3 (-z), a direcao para onde a face
 * aponta (e sua normal). (x0,z0)-(x1,z1) e a celula; a e b sao as pontas da face, esquerda e
 * direita vistas de fora, o que da o sentido anti-horario que o back-face culling exige.
 * Textura: u vai de 0 a 1 ao longo da face e v e a altura, entao a imagem repete a cada 1 de
 * altura (o peitoril da janela e a parede ficam na mesma escala). */
static void wall_side_h(int d, float x0, float z0, float x1, float z1, float y0, float y1)
{
    static const float NX[4] = { 1, -1, 0, 0 }, NZ[4] = { 0, 0, 1, -1 };
    float ax, az, bx, bz;                                         /* ponta esquerda (a) e direita (b) vistas de fora */
    if (d == 0)      { ax = x1; az = z1; bx = x1; bz = z0; }
    else if (d == 1) { ax = x0; az = z0; bx = x0; bz = z1; }
    else if (d == 2) { ax = x0; az = z1; bx = x1; bz = z1; }
    else             { ax = x1; az = z0; bx = x0; bz = z0; }
    glNormal3f(NX[d], 0, NZ[d]);                                  /* normal da face, para a iluminacao */
    glBegin(GL_QUADS);
    glTexCoord2f(0, y0); glVertex3f(ax, y0, az);
    glTexCoord2f(1, y0); glVertex3f(bx, y0, bz);
    glTexCoord2f(1, y1); glVertex3f(bx, y1, bz);
    glTexCoord2f(0, y1); glVertex3f(ax, y1, az);
    glEnd();
}

static void wall_side(int d, float x0, float z0, float x1, float z1)
{
    wall_side_h(d, x0, z0, x1, z1, 0.0f, WALL_HEIGHT);
}

/* Tampo plano na altura y (parede, peitoril, travessa), sem textura. */
static void flat_top(float x0, float z0, float x1, float z1, float y)
{
    glNormal3f(0, 1, 0);
    glBegin(GL_QUADS);
    glVertex3f(x0, y, z0);
    glVertex3f(x0, y, z1);
    glVertex3f(x1, y, z1);
    glVertex3f(x1, y, z0);
    glEnd();
}

/* ---------- Janela (%) ----------
 * Peitoril (parede baixa), vidro ate a altura da parede e travessa no topo, na linha das
 * paredes vizinhas para emendar com elas. O peitoril fica abaixo da bala, que passa por cima. */
#define SILL_HEIGHT  0.55f
#define FRAME_THICK  0.18f   /* largura da travessa (vista de cima) */
#define FRAME_HEIGHT 0.12f
#define GLASS_THICK  0.06f

static int is_wall_like(int x, int z)
{
    if (x < 0 || z < 0 || x >= g.level.w || z >= g.level.h) return 0;
    return g.level.tiles[z][x] == TILE_WALL || g.level.tiles[z][x] == TILE_WINDOW ||
           g.level.tiles[z][x] == TILE_DOOR;
}

/* 1 = a janela corre ao longo de x (paredes a esquerda/direita), 0 = ao longo de z. */
static int window_along_x(int x, int z)
{
    if (is_wall_like(x - 1, z) || is_wall_like(x + 1, z)) return 1;
    if (is_wall_like(x, z - 1) || is_wall_like(x, z + 1)) return 0;
    return 1;
}

/* Caixa de y0 a y1 ao longo da janela (comprimento 1 celula, largura 'thick'). */
static void window_bar(int x, int z, float thick, float y0, float y1)
{
    glPushMatrix();
    glTranslatef(x + 0.5f, (y0 + y1) / 2, z + 0.5f);
    if (window_along_x(x, z)) glScalef(1.0f, y1 - y0, thick);
    else                      glScalef(thick, y1 - y0, 1.0f);
    glutSolidCube(1.0);
    glPopMatrix();
}

/* Vidros: transparencia por blending (alfa). Desenhados depois de tudo que e opaco e sem escrever
 * no z-buffer, para o que esta atras continuar aparecendo. */
static void draw_window_glass(void)
{
    int x, z;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColor4f(0.65f, 0.90f, 1.0f, 0.50f);
    for (z = 0; z < g.level.h; z++)
        for (x = 0; x < g.level.w; x++)
            if (g.level.tiles[z][x] == TILE_WINDOW)
                window_bar(x, z, GLASS_THICK, SILL_HEIGHT, WALL_HEIGHT - FRAME_HEIGHT);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

/* Cada parede desenha so os lados que dao para um espaco aberto (os outros nunca aparecem) e um
 * tampo escuro. A janela ganha peitoril e travessa; o vidro vem depois, em draw_window_glass. */
static void draw_walls(void)
{
    static const int DX[4] = { 1, -1, 0, 0 }, DZ[4] = { 0, 0, 1, -1 };   /* vizinhos, na ordem de 'd' */
    int x, z, d;
    GLuint tex = get_texture("assets/textures/parede.tga", 1);
    for (z = 0; z < g.level.h; z++)
        for (x = 0; x < g.level.w; x++) {
            float c[3];
            if (g.level.tiles[z][x] == TILE_WINDOW) {           /* peitoril + travessa */
                wall_tint(x, z, c);
                if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); }
                glColor3fv(c);
                for (d = 0; d < 4; d++) {
                    int nx = x + DX[d], nz = z + DZ[d];
                    if (nx < 0 || nz < 0 || nx >= g.level.w || nz >= g.level.h) continue;
                    if (g.level.tiles[nz][nx] == TILE_WALL || g.level.tiles[nz][nx] == TILE_VOID ||
                        g.level.tiles[nz][nx] == TILE_WINDOW) continue;
                    wall_side_h(d, (float)x, (float)z, x + 1.0f, z + 1.0f, 0.0f, SILL_HEIGHT);
                }
                glDisable(GL_TEXTURE_2D);
                glColor3f(c[0] * 0.55f, c[1] * 0.55f, c[2] * 0.55f);
                flat_top((float)x, (float)z, x + 1.0f, z + 1.0f, SILL_HEIGHT);
                window_bar(x, z, FRAME_THICK, WALL_HEIGHT - FRAME_HEIGHT, WALL_HEIGHT);
                continue;
            }
            if (g.level.tiles[z][x] != TILE_WALL) continue;
            wall_tint(x, z, c);
            if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); }
            glColor3fv(c);
            for (d = 0; d < 4; d++) {                            /* so os lados que dao para um espaco aberto */
                int nx = x + DX[d], nz = z + DZ[d];
                if (nx < 0 || nz < 0 || nx >= g.level.w || nz >= g.level.h) continue;
                /* parede vizinha ou vazio (fora do mapa, ninguem ve): sem face */
                if (g.level.tiles[nz][nx] == TILE_WALL || g.level.tiles[nz][nx] == TILE_VOID) continue;
                wall_side(d, (float)x, (float)z, x + 1.0f, z + 1.0f);
            }
            glDisable(GL_TEXTURE_2D);
            glColor3f(c[0] * 0.55f, c[1] * 0.55f, c[2] * 0.55f); /* tampo da parede: liso e mais escuro */
            flat_top((float)x, (float)z, x + 1.0f, z + 1.0f, WALL_HEIGHT);
        }
}

/* ---------- modelos .obj ----------
 * O model.c le o arquivo (triangulos com cor chapada e normais); aqui cada modelo vira uma
 * display list do OpenGL, criada na primeira vez que e desenhado e reaproveitada depois.
 * Arquivo ausente ou invalido: avisa uma vez e quem chamou desenha a caixa de antes. */
/* Display list = comandos gravados uma vez e repetidos com glCallList, sem refazer o
 * glBegin/glVertex a cada quadro. */
#define MODEL_CACHE 32
typedef struct { const char *path; GLuint list; } ModelSlot;
static ModelSlot models[MODEL_CACHE];
static ModelData modelBuf;

static GLuint get_model(const char *path)
{
    int i, t, c;
    GLuint list, tex = 0;
    for (i = 0; i < MODEL_CACHE && models[i].path; i++)
        if (strcmp(models[i].path, path) == 0) return models[i].list;
    if (i == MODEL_CACHE) return 0;
    models[i].path = path;
    if (!model_parse(path, &modelBuf)) {
        fprintf(stderr, "modelo: nao abriu %s\n", path);
        return 0;
    }
    if (modelBuf.texture[0]) tex = get_texture(modelBuf.texture, 0);   /* criada ANTES da lista (nao entra nela) */
    list = glGenLists(1);
    glNewList(list, GL_COMPILE);              /* GL_COMPILE: so grava, nao desenha agora */
    if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); }
    glBegin(GL_TRIANGLES);
    for (t = 0; t < modelBuf.tris; t++) {     /* o model.c entrega por triangulo: cor, e por vertice (c): normal, uv e posicao */
        glColor3fv(modelBuf.col[t]);
        for (c = 0; c < 3; c++) {
            glNormal3fv(&modelBuf.nor[t][c * 3]);
            if (tex) glTexCoord2fv(&modelBuf.uv[t][c * 2]);
            glVertex3fv(&modelBuf.pos[t][c * 3]);
        }
    }
    glEnd();
    if (tex) glDisable(GL_TEXTURE_2D);
    glEndList();
    models[i].list = list;
    return list;
}

/* Moveis do cenario: o modelo .obj da tabela (scenery.c) ou, sem ele, uma caixa de cor.
 * Modelo de 2 celulas (mesa, sofa, cama): duas celulas vizinhas com o mesmo movel formam uma
 * peca inteira; uma celula sobrando recebe o mesmo modelo espremido a meia largura. */
static unsigned char propDone[LEVEL_MAX_H][LEVEL_MAX_W];   /* celula ja desenhada junto com a vizinha */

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
                glTranslatef(x + 1.0f, 0.0f, z + 0.5f);          /* centro das duas celulas */
            } else {
                glTranslatef(x + 0.5f, 0.0f, z + 0.5f);          /* centro da celula */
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
    GLuint list = get_model("assets/models/porta.obj");   /* folha de madeira: dobradica em x = 0, ao longo de +x */
    glDisable(GL_CULL_FACE);                              /* a folha e uma placa: aparece dos dois lados */
    for (i = 0; i < g.level.doorCount; i++) {
        const Door *d = &g.level.doors[i];
        float swing = d->open * 90.0f * (d->side ? d->side : 1);   /* graus: open vai de 0 (fechada) a 1; side = +1/-1 e o lado */
        glPushMatrix();
        /* 4 casos (horizontal ou vertical, folha normal ou espelhada): leva a origem do modelo
         * para a dobradica, gira pelo angulo da porta e deita a folha no sentido certo. A segunda
         * folha da porta dupla (mirror) tem a dobradica na outra ponta e gira ao contrario,
         * para as duas irem para o mesmo lado (side) abrindo como saloon */
        if (d->horizontal && !d->mirror) {
            glTranslatef((float)d->tx, 0.0f, d->ty + 0.5f);   /* dobradica na ponta esquerda */
            glRotatef(-swing, 0, 1, 0);
        } else if (d->horizontal) {
            glTranslatef(d->tx + 1.0f, 0.0f, d->ty + 0.5f);   /* dobradica na ponta direita */
            glRotatef(swing, 0, 1, 0);
            glRotatef(180.0f, 0, 1, 0);                       /* folha ao longo de -x */
        } else if (!d->mirror) {
            glTranslatef(d->tx + 0.5f, 0.0f, (float)d->ty);   /* dobradica na ponta de cima */
            glRotatef(swing, 0, 1, 0);
            glRotatef(-90.0f, 0, 1, 0);                       /* deita a folha ao longo de +z */
        } else {
            glTranslatef(d->tx + 0.5f, 0.0f, d->ty + 1.0f);   /* dobradica na ponta de baixo */
            glRotatef(-swing, 0, 1, 0);
            glRotatef(90.0f, 0, 1, 0);                        /* folha ao longo de -z */
        }
        if (list) {
            glColor3f(1, 1, 1);
            glCallList(list);
        } else {                                              /* sem o modelo: caixa ciano de antes */
            glColor3f(0.0f, 0.85f, 0.95f);
            draw_box(0.5f, 0.0f, 1.0f, 1.2f, 0.12f);
        }
        glPopMatrix();
    }
    glEnable(GL_CULL_FACE);
}

static void weapon_color(WeaponType w)
{
    switch (w) {
    case WEAPON_BAT:     glColor3f(0.65f, 0.42f, 0.20f); break;
    case WEAPON_PISTOL:  glColor3f(0.75f, 0.75f, 0.80f); break;
    case WEAPON_SHOTGUN: glColor3f(0.70f, 0.15f, 0.10f); break;
    case WEAPON_RIFLE:   glColor3f(0.20f, 0.45f, 0.20f); break;
    case WEAPON_KNIFE:   glColor3f(0.80f, 0.80f, 0.85f); break;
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
    "assets/models/faca.obj",       /* WEAPON_KNIFE */
};

static int draw_weapon_model(WeaponType w)
{
    GLuint list = (w > WEAPON_NONE && w < WEAPON_COUNT) ? get_model(WEAPON_MODEL[w]) : 0;
    if (!list) return 0;
    glPushMatrix();
    glRotatef(90.0f, 1, 0, 0);
    glCallList(list);
    glPopMatrix();
    return 1;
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

/* ---------- Personagens: corpo + pernas (anim.cpp) ----------
 * Todos os modelos estao de pe em y = 0 e olham para +z, com ~1,97 de altura no Blender.
 * Girar 90 - angulo leva +z para a direcao do angulo (angulo 0 = +x). O corpo gira com a
 * mira (Entity.angle) e as pernas com o movimento (Entity.legsAngle). */
#define ANIM_SCALE   0.55f     /* altura no jogo: ~1,08 celula */
#define RAD2DEG      57.29578f
#define WALK_STRIDE  1.6f      /* distancia andada (celulas) em um ciclo da animacao de passo */
#define WALK_HOLD_MS 120       /* parou de andar ha menos que isso: ainda conta como andando */
#define SWING_TIME   0.22f     /* duracao do golpe de taco/faca e do soco (s) */
#define HELD_SCALE   0.70f     /* tamanho da arma na mao (no chao ela fica 1,3) */
#define SHOULDER_X   0.22f     /* ombro direito no espaco do modelo: a arma de uma mao aponta
                                  do ombro para a mao (so na horizontal) */

/* Onde a mao segura cada arma, no espaco do modelo da arma (comprimento em x, cano ou
 * lamina em +x, cabo em -x), e quanto a arma inclina para cima na mao (graus).
 * Para uma arma nova: uma linha em cada tabela, na ordem do enum WeaponType. */
static const float WEAPON_GRIP[WEAPON_COUNT]  = { 0, -0.30f, -0.15f, -0.25f, -0.12f, -0.16f };
static const float WEAPON_PITCH[WEAPON_COUNT] = { 0,  45.0f,  0.0f,   0.0f,   0.0f,  0.0f };

/* Estado so do desenho, por personagem (0 = jogador, 1.. = inimigos): a logica do jogo
 * nao depende dele. */
#define CHAR_SLOTS (MAX_ENEMIES + 1)
static float lastPhase[CHAR_SLOTS], lastCooldown[CHAR_SLOTS];
static int   lastStepMs[CHAR_SLOTS];
static unsigned char punchRight[CHAR_SLOTS];

/* Pose do corpo para a arma na mao. */
static AnimId hold_pose(WeaponType w)
{
    switch (w) {
    case WEAPON_PISTOL:  return POSE_UPPER_PISTOL;
    case WEAPON_SHOTGUN:
    case WEAPON_RIFLE:   return POSE_UPPER_TWOHAND;
    case WEAPON_BAT:
    case WEAPON_KNIFE:   return POSE_UPPER_MELEE;
    default:             return POSE_UPPER;
    }
}

/* Arma presa na mao, no espaco do modelo do corpo (ja girado e escalado). Arma de duas
 * maos: aponta da mao de tras (direita) para a da frente; de uma mao: do ombro para a mao.
 * A mao e lida do proprio quadro, entao a arma acompanha o golpe. */
static void draw_weapon_in_hand(WeaponType w, AnimId pose, float progress)
{
    float r[3], l[3], d[3], horiz;   /* maos direita e esquerda e direcao da arma (espaco do modelo); horiz = |d| no plano XZ */
    GLuint list;
    if (w == WEAPON_NONE || !anim_hand(pose, progress, HAND_RIGHT, r)) return;
    if (pose == POSE_UPPER_TWOHAND && anim_hand(pose, progress, HAND_LEFT, l)) {
        d[0] = l[0] - r[0]; d[1] = l[1] - r[1]; d[2] = l[2] - r[2];
    } else {
        d[0] = r[0] - SHOULDER_X; d[1] = 0.0f; d[2] = r[2];
    }
    horiz = sqrtf(d[0] * d[0] + d[2] * d[2]);
    if (horiz < 1e-3f) { d[0] = 0; d[2] = 1; horiz = 1; }        /* d vertical: qualquer direcao serve */

    /* O OpenGL aplica as transformacoes dos vertices de baixo para cima: primeiro o cabo vai
     * para a origem, depois escala, inclina, vira para a direcao d e por fim vai para a mao. */
    glPushMatrix();
    glTranslatef(r[0], r[1], r[2]);
    glRotatef(atan2f(-d[2], d[0]) * RAD2DEG, 0, 1, 0);           /* giro em Y: +x da arma -> direcao d no plano */
    glRotatef(atan2f(d[1], horiz) * RAD2DEG + WEAPON_PITCH[w], 0, 0, 1);   /* inclina para cima/baixo + a propria da arma */
    glScalef(HELD_SCALE / ANIM_SCALE, HELD_SCALE / ANIM_SCALE, HELD_SCALE / ANIM_SCALE);
    glTranslatef(-WEAPON_GRIP[w], 0, 0);                         /* cabo na mao */
    list = get_model(WEAPON_MODEL[w]);
    if (list) {
        glCallList(list);                                        /* de pe: cabo para baixo */
    } else {
        weapon_color(w);
        glScalef(0.4f, 0.12f, 0.08f);
        glutSolidCube(1.0);
    }
    glPopMatrix();
}

/* Personagem deitado (derrubado ou morto): um modelo de corpo inteiro. */
static int draw_lying(const Entity *e, AnimId pose, float r, float gr, float b)
{
    int ok;
    glPushMatrix();
    glTranslatef(e->pos.x, 0.04f, e->pos.y);                   /* o modelo afunda um pouco */
    glRotatef(90.0f - e->angle * RAD2DEG, 0, 1, 0);
    glScalef(ANIM_SCALE, ANIM_SCALE, ANIM_SCALE);
    glColor3f(r, gr, b);
    ok = anim_draw(pose, 0.0f);
    glPopMatrix();
    return ok;
}

/* Desenho antigo (caixa), se os modelos nao carregarem. */
static void draw_box_character(const Entity *e, float r, float gr, float b)
{
    glPushMatrix();
    glColor3f(r, gr, b);
    if (e->state == AI_STUNNED) {
        glTranslatef(e->pos.x, 0.12f, e->pos.y);
        glRotatef(-e->angle * RAD2DEG, 0, 1, 0);
        glScalef(1.0f, 0.35f, 1.0f);
        glutSolidCube(0.7);
    } else {
        glTranslatef(e->pos.x, 0.5f, e->pos.y);
        glRotatef(-e->angle * RAD2DEG, 0, 1, 0);
        glutSolidCube(0.7);
    }
    glPopMatrix();
}

/* Um personagem (jogador ou inimigo) na cor (r, gr, b): morto ("dead", so enfeite),
 * atordoado ("downed") ou de pe (pernas + corpo com a pose da arma + a arma na mao).
 * 'slot' indexa o estado de desenho guardado entre quadros (0 = jogador, i + 1 = inimigo i).
 * Os modelos do glm trazem normais por face (sombreamento flat); o cenario usa o suave. */
static void draw_character(const Entity *e, int slot, float r, float gr, float b)
{
    int now = glutGet(GLUT_ELAPSED_TIME);
    AnimId upper;
    float upperProgress = 0.0f;
    int moving;

    if (!e->alive) {
        if (e->state == AI_DEAD) draw_lying(e, POSE_DEAD, r * 0.45f, gr * 0.45f, b * 0.45f);
        return;
    }
    if (e->state == AI_STUNNED) {
        if (!draw_lying(e, POSE_DOWNED, r * 0.7f, gr * 0.7f, b * 0.7f))
            draw_box_character(e, r * 0.6f, gr * 0.6f, b * 0.6f);
        return;
    }

    /* andando: walkPhase mudou ha pouco (o desenho pode rodar mais vezes que a logica) */
    if (e->walkPhase != lastPhase[slot]) { lastPhase[slot] = e->walkPhase; lastStepMs[slot] = now; }
    moving = now - lastStepMs[slot] < WALK_HOLD_MS;

    /* golpe corpo a corpo: o cooldown acabou de subir = golpe novo; o soco alterna a mao.
     * elapsed = tempo desde o golpe; durante SWING_TIME toca a animacao, com progresso 0..1. */
    upper = hold_pose(e->weapon);
    if (!weapon_is_ranged(e->weapon)) {
        float total = weapon_cooldown(e->weapon), elapsed = total - e->cooldown;
        if (e->cooldown > lastCooldown[slot] + 1e-4f && e->weapon == WEAPON_NONE)
            punchRight[slot] = !punchRight[slot];
        if (e->cooldown > 0 && elapsed >= 0 && elapsed < SWING_TIME) {
            upper = e->weapon != WEAPON_NONE ? ANIM_SWING
                  : punchRight[slot]         ? ANIM_PUNCH_R : ANIM_PUNCH_L;
            upperProgress = elapsed / SWING_TIME;
        }
    }
    lastCooldown[slot] = e->cooldown;                  /* para comparar no proximo quadro */

    glPushMatrix();
    glTranslatef(e->pos.x, 0.0f, e->pos.y);
    glColor3f(r, gr, b);

    /* Pernas: o modelo so anda de frente. Se o passo forma mais de 90 graus com a mira, as
     * pernas giram 180 graus e a caminhada toca ao contrario (senao os pes ficariam para tras). */
    {
        float legs = e->legsAngle;
        float stride = fmodf(e->walkPhase, WALK_STRIDE) / WALK_STRIDE;   /* ponto do ciclo de passo, 0..1 */
        if (cosf(legs - e->angle) < 0.0f) {
            legs += 3.14159265f;
            stride = 1.0f - stride;
        }
        glPushMatrix();
        glRotatef(90.0f - legs * RAD2DEG, 0, 1, 0);
        glScalef(ANIM_SCALE, ANIM_SCALE, ANIM_SCALE);
        if (moving) anim_draw(ANIM_WALK, stride);
        else        anim_draw(POSE_LEGS, 0.0f);
        glPopMatrix();
    }

    glPushMatrix();                                              /* corpo: direcao da mira */
    glRotatef(90.0f - e->angle * RAD2DEG, 0, 1, 0);
    glScalef(ANIM_SCALE, ANIM_SCALE, ANIM_SCALE);
    if (anim_draw(upper, upperProgress)) {                       /* devolve 0 se o modelo nao carregou */
        draw_weapon_in_hand(e->weapon, upper, upperProgress);
        glPopMatrix();                                           /* fecha o corpo */
        glPopMatrix();                                           /* fecha o personagem */
        return;
    }
    glPopMatrix();
    glPopMatrix();
    draw_box_character(e, r, gr, b);                             /* modelos nao carregaram */
}

/* Anel no chao sob o personagem (opcao de acessibilidade): mostra quem e quem sem depender so da cor. */
static void draw_ring(const Entity *e, const float c[3], float radius)
{
    int i;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);         /* guarda luz, culling e cor para restaurar no fim */
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);                              /* a faixa e plana: aparece de qualquer lado */
    glColor3f(c[0], c[1], c[2]);
    glBegin(GL_QUAD_STRIP);                               /* a cada angulo: um vertice no raio e outro 0,09 mais fora */
    for (i = 0; i <= 24; i++) {
        float a = (float)i / 24.0f * 6.2831853f, cs = cosf(a), sn = sinf(a);
        glVertex3f(e->pos.x + cs * radius,          0.04f, e->pos.y + sn * radius);
        glVertex3f(e->pos.x + cs * (radius + 0.09f), 0.04f, e->pos.y + sn * (radius + 0.09f));
    }
    glEnd();
    glPopAttrib();
}

static void draw_enemies(void)
{
    const Palette *pal = palette();
    int i;
    for (i = 0; i < g.enemyCount; i++) {
        const Entity *e = &g.enemies[i];
        if (cfg.enemyRing && e->alive) draw_ring(e, pal->enemy, 0.55f);
        draw_character(e, i + 1, pal->enemy[0], pal->enemy[1], pal->enemy[2]);
    }
}

/* Execucao: o modelo do jogador vira a animacao de corpo inteiro da arma com que ele
 * executa (a arma de fogo ja caiu no chao, entao ela usa a do punho). */
static int draw_execution(const Entity *pl)
{
    AnimId id = pl->weapon == WEAPON_BAT   ? ANIM_EXEC_BAT
              : pl->weapon == WEAPON_KNIFE ? ANIM_EXEC_KNIFE
              :                              ANIM_EXEC;
    float progress = 1.0f - pl->actionTimer / pl->actionDuration;
    int ok;
    glPushMatrix();
    glTranslatef(pl->pos.x, 0.0f, pl->pos.y);
    glRotatef(90.0f - pl->angle * RAD2DEG, 0, 1, 0);
    glScalef(ANIM_SCALE, ANIM_SCALE, ANIM_SCALE);
    glColor3fv(palette()->player);
    ok = anim_draw(id, progress);
    glPopMatrix();
    return ok;
}

/* Esquiva: rastro de tres copias transparentes para tras e o personagem inteiro numa cambalhota
 * ao longo da direcao da esquiva, com o corpo azul claro enquanto vale a invulnerabilidade
 * (i-frames). O personagem (draw_character) desenha na posicao do mundo, entao o giro usa o
 * pivo no meio do corpo: leva o pivo para a origem, gira e traz de volta. */
#define DODGE_PIVOT_Y 0.45f

static void draw_dodge(const Entity *pl)
{
    float elapsed = pl->actionDuration - pl->actionTimer;
    float roll = 360.0f * elapsed / pl->actionDuration;        /* uma volta completa ao longo da esquiva */
    int k;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (k = 1; k <= 3; k++) {                                   /* rastro: copias mais para tras e mais transparentes */
        glColor4f(palette()->player[0], palette()->player[1], palette()->player[2], 0.35f - 0.09f * k);
        glPushMatrix();
        glTranslatef(pl->pos.x - pl->dodgeDir.x * 0.4f * k, 0.4f, pl->pos.y - pl->dodgeDir.y * 0.4f * k);
        glutSolidCube(0.6);
        glPopMatrix();
    }
    glPopAttrib();

    glPushMatrix();
    glTranslatef(pl->pos.x, DODGE_PIVOT_Y, pl->pos.y);
    glRotatef(roll, pl->dodgeDir.y, 0, -pl->dodgeDir.x);         /* eixo horizontal perpendicular a direcao: rola para frente */
    glTranslatef(-pl->pos.x, -DODGE_PIVOT_Y, -pl->pos.y);
    if (elapsed < DODGE_IFRAMES) draw_character(pl, 0, palette()->dodge[0], palette()->dodge[1], palette()->dodge[2]);   /* cor propria: invulneravel */
    else                         draw_character(pl, 0, palette()->player[0], palette()->player[1], palette()->player[2]);
    glPopMatrix();
}

static void draw_player(void)
{
    const Entity *pl = &g.player;
    if (pl->alive && pl->action == ACTION_EXECUTE && draw_execution(pl)) return;
    if (pl->alive && pl->action == ACTION_DODGE) { draw_dodge(pl); return; }
    if (cfg.enemyRing && pl->alive) draw_ring(pl, palette()->player, 0.55f);
    draw_character(pl, 0, palette()->player[0], palette()->player[1], palette()->player[2]);
}

/* Golpes: a reta do disparo (linha sem iluminacao) e o objeto que corre por ela.
 * Rosa = do jogador, laranja = de inimigo. */
static void side_color(const Bullet *b, float k)
{
    const float *c = b->fromPlayer ? palette()->player : palette()->enemyShot;
    glColor3f(c[0] * k, c[1] * k, c[2] * k);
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

        if (b->kind == SHOT_MELEE) {                 /* golpe: caixa do tamanho da hitbox (azul se so atordoa) */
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
            glRotatef(g.time * 720.0f, 0, 1, 0);     /* arma girando no ar: 2 voltas por segundo */
            if (!draw_weapon_model(b->weapon)) {
                glScalef(THROW_RADIUS * 2.6f, 0.12f, THROW_RADIUS);
                weapon_color(b->weapon);
                glutSolidCube(1.0);
            }
        }
        glPopMatrix();
    }
}

void render(void)
{
    /* Luz principal: branca quente, sobre o jogador (mostra as cores reais dos materiais).
     * Luz de realce: magenta, de outro lado e fraca, so para o toque neon nas paredes.
     * Posicao { x, y, z, w }: w = 1 e luz posicional (w = 0 seria direcional, como o sol). */
    GLfloat lightPos[]  = { g.player.pos.x, 6.0f, g.player.pos.y, 1.0f };
    GLfloat lightCol[]  = { 0.95f, 0.88f, 0.78f, 1.0f };
    GLfloat accentPos[] = { g.player.pos.x - 6.0f, 3.0f, g.player.pos.y + 5.0f, 1.0f };
    GLfloat accentCol[] = { 0.30f, 0.06f, 0.22f, 1.0f };

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (g.state == STATE_MENU) { ui_menu(); return; }              /* menu e opcoes do menu: so interface 2D, sem cena */
    if (g.state == STATE_OPTIONS && g.optionsReturn == STATE_MENU) { ui_options(); return; }   /* opcoes do menu inicial: sem cena */
    set_camera();

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);   /* depois do gluLookAt: fica no mundo */
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightCol);
    glLightfv(GL_LIGHT1, GL_POSITION, accentPos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, accentCol);

    /* opacos primeiro (o z-buffer resolve quem esta na frente), vidro por ultimo, HUD 2D por cima */
    draw_floor();
    draw_walls();
    draw_doors();
    draw_props();
    draw_pickups();
    draw_enemies();
    draw_player();
    draw_shots();
    draw_window_glass();               /* transparente: depois de tudo que e opaco */
    ui_hud();
}

/* Pixel do mouse -> ponto do chao (picking da mira). O pixel define um raio na cena: o gluUnProject desprojeta o
 * pixel no plano proximo (profundidade 0) e no distante (1), dando dois pontos P0 e P1 dele. O
 * raio cruza o chao (y = 0) em P0 + t (P1 - P0), com t = y0 / (y0 - y1); x e z desse ponto
 * sao a posicao no jogo (ver Input.mouseWorld). */
Vec2 screen_to_world(int mx, int my)
{
    GLdouble x0, y0, z0, x1, y1, z1;
    double wy = viewport[3] - my;   /* origem do GLUT e no topo; a do OpenGL, embaixo */
    Vec2 p = { g.player.pos.x, g.player.pos.y };

    gluUnProject(mx, wy, 0.0, mvMatrix, projMatrix, viewport, &x0, &y0, &z0);
    gluUnProject(mx, wy, 1.0, mvMatrix, projMatrix, viewport, &x1, &y1, &z1);

    if (fabs(y1 - y0) < 1e-9) return p;   /* raio paralelo ao chao: sem cruzamento, fica no jogador */
    double t = y0 / (y0 - y1);
    p.x = (float)(x0 + t * (x1 - x0));
    p.y = (float)(z0 + t * (z1 - z0));
    return p;
}
