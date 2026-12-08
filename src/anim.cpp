/* anim.cpp - ponte entre o jogo (C) e o glm (C++): animacoes por quadros-chave.
 *
 * Cada animacao e uma pasta com um .obj por quadro, exportado do Blender com a opcao
 * "Animation": prefixo0001.obj, prefixo0002.obj, ... O numero de quadros e contado sozinho.
 * Cada quadro e lido com glmReadOBJ e guardado num GLManimation; o desenho usa
 * glmDrawAnimation, como no exemplo do glm. Nao ha interpolacao: o progresso de 0 a 1
 * escolhe o quadro inteiro mais proximo.
 *
 * O glm encerra o programa (exit) se faltar um arquivo; por isso cada .obj e .mtl e
 * conferido antes de chamar glmReadOBJ. Se faltar, a animacao fica vazia e o jogo segue
 * com o desenho antigo.
 */
#include <stdio.h>
#include "platform.h"
#include "glm.h"
#include "anim.h"

typedef struct {
    const char *folder;      /* pasta dos quadros */
    const char *prefix;      /* nome de cada arquivo antes do numero de 4 digitos */
} AnimInfo;

static const AnimInfo ANIMS[ANIM_COUNT] = {
    /* ANIM_EXEC       */ { "assets/Anims/Exec",      "human_low_ik" },
    /* ANIM_EXEC_BAT   */ { "assets/Anims/TacoExec",  "human_low_ik" },
    /* ANIM_EXEC_KNIFE */ { "assets/Anims/KnifeExec", "human_low_ik" },
};

#define MAX_FRAMES 240       /* limite de seguranca por animacao */

static GLManimation *anims[ANIM_COUNT];

static bool file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static GLManimation *load(AnimId id)
{
    const AnimInfo *ai = &ANIMS[id];
    GLManimation *a = new GLManimation;
    char obj[512], mtl[512];
    int k;

    a->_id = id;
    a->name = ai->folder;
    a->keyframes = 0;
    for (k = 1; k <= MAX_FRAMES; k++) {
        GLMmodel *m;
        snprintf(obj, sizeof obj, "%s/%s%04d.obj", ai->folder, ai->prefix, k);
        snprintf(mtl, sizeof mtl, "%s/%s%04d.mtl", ai->folder, ai->prefix, k);
        if (!file_exists(obj)) break;
        if (!file_exists(mtl)) {
            fprintf(stderr, "anim: falta %s; a animacao para no quadro %d\n", mtl, k - 1);
            break;
        }
        m = glmReadOBJ(obj);
        glmFacetNormals(m);                   /* uma normal por face: visual low poly (GLM_FLAT) */
        a->models.push_back(m);
        a->keyframes++;
    }
    if (a->keyframes == 0) fprintf(stderr, "anim: nenhum quadro em %s\n", ai->folder);
    return a;
}

extern "C" void anim_init(void)
{
    for (int i = 0; i < ANIM_COUNT; i++)
        anims[i] = load((AnimId)i);
}

extern "C" int anim_draw(AnimId id, float progress)
{
    GLManimation *a;
    int frame;
    if (id < 0 || id >= ANIM_COUNT || !(a = anims[id]) || a->keyframes == 0) return 0;
    if (progress < 0) progress = 0;
    if (progress > 1) progress = 1;
    frame = (int)(progress * (a->keyframes - 1) + 0.5f);
    glmDrawAnimation(a, frame, GLM_FLAT);   /* sem GLM_MATERIAL: a cor vem do glColor de quem chama */
    return 1;
}
