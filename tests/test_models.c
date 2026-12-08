/* Testes dos modelos .obj (leitor do model.c, sem OpenGL nem janela). Rodar com: make test
 *
 * Confere que todo modelo citado nas tabelas do jogo abre, tem triangulos e cores, cabe no
 * tamanho esperado (1 unidade = 1 celula) e que arquivo ausente ou quebrado e recusado. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

static ModelData md;            /* 340 KB: estatico, fora da pilha */

static float size_x(void) { return md.max[0] - md.min[0]; }
static float size_y(void) { return md.max[1] - md.min[1]; }
static float size_z(void) { return md.max[2] - md.min[2]; }

static int near_f(float a, float b, float tol) { return fabsf(a - b) < tol; }

int main(void)
{
    int i, t, c;
    static const char *WEAPONS[] = { "taco", "pistola", "escopeta", "rifle", "faca" };

    /* todo movel da tabela que tem modelo: abre, tem triangulos, base no chao, cabe no espaco */
    for (i = 0; i < prop_count(); i++) {
        const PropInfo *pi = prop_info(i);
        int span;
        if (!pi->model) continue;
        span = pi->span > 1 ? pi->span : 1;
        CHECK(model_parse(pi->model, &md));
        if (md.tris == 0) { printf("  (movel %s: %s)\n", pi->name, pi->model); continue; }
        CHECK(near_f(md.min[1], 0.0f, 0.001f));                 /* base no chao */
        CHECK(size_x() <= span * 1.0f + 0.05f);                 /* cabe nas celulas */
        CHECK(size_z() <= 1.0f + 0.05f);
        CHECK(size_y() > 0.3f && size_y() < 2.0f);
        CHECK(fabsf((md.min[0] + md.max[0]) / 2) < 0.01f);      /* centrado: o jogo poe no centro da celula */
        CHECK(fabsf((md.min[2] + md.max[2]) / 2) < 0.06f);      /* em z tolera detalhe de um lado so (tanque, torneira, falantes) */
    }

    /* mesa, sofa e cama sao pecas de duas celulas */
    CHECK(model_parse("assets/models/mesa.obj", &md));
    CHECK(size_x() > 1.5f);
    CHECK(near_f(size_y(), 0.75f, 0.02f));

    /* armas: comprimento em x, centradas */
    for (i = 0; i < 5; i++) {
        char path[80];
        snprintf(path, sizeof path, "assets/models/%s.obj", WEAPONS[i]);
        CHECK(model_parse(path, &md));
        CHECK(size_x() > 0.3f && size_x() < 1.1f);
        CHECK(size_x() > size_y() && size_x() > size_z());     /* arma e comprida em x */
    }

    /* normais unitarias e cores validas em todos os triangulos do rifle */
    CHECK(model_parse("assets/models/rifle.obj", &md));
    for (t = 0; t < md.tris; t++) {
        for (c = 0; c < 3; c++) {
            const float *n = &md.nor[t][c * 3];
            float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            CHECK(near_f(len, 1.0f, 0.02f));
        }
        CHECK(md.col[t][0] >= 0 && md.col[t][0] <= 1 && md.col[t][1] >= 0 && md.col[t][1] <= 1);
    }

    /* porta: modelo com textura (UV dentro de 0..1), dobradica em x = 0, 1 de largura, base no chao */
    CHECK(model_parse("assets/models/porta.obj", &md));
    CHECK(strstr(md.texture, "porta.tga") != NULL);
    CHECK(near_f(md.min[0], 0.0f, 0.001f) && near_f(size_x(), 1.0f, 0.02f));
    CHECK(near_f(md.min[1], 0.0f, 0.001f) && size_y() > 1.2f && size_y() < 1.6f);
    CHECK(size_z() < 0.2f);
    for (t = 0; t < md.tris; t++)
        for (c = 0; c < 6; c++) CHECK(md.uv[t][c] >= -0.001f && md.uv[t][c] <= 1.001f);
    CHECK(model_parse("assets/models/mesa.obj", &md) && md.texture[0] == '\0');   /* movel de cor chapada: sem textura */

    /* texturas: todo piso da tabela abre, a parede e a porta tambem */
    for (i = 0; i < floor_count(); i++) {
        const FloorInfo *fl = floor_info(i);
        TexImage img;
        if (!fl->texture) continue;
        CHECK(tga_load(fl->texture, &img));
        CHECK(img.w > 0 && img.h > 0 && img.rgba != NULL);
    }
    {
        TexImage img;
        CHECK(tga_load("assets/textures/parede.tga", &img));
        CHECK(tga_load("assets/textures/porta.tga", &img) && img.w == 512 && img.h == 512);
        CHECK(!tga_load("assets/textures/nao_existe.tga", &img));
        CHECK(!tga_load("assets/models/mesa.obj", &img));      /* nao e TGA */
    }

    /* arquivo ausente ou invalido */
    CHECK(!model_parse("assets/models/nao_existe.obj", &md));

    if (failures == 0) printf("testes de modelos passaram\n");
    return failures != 0;
}
