/* anim.cpp - ponte entre o jogo (C) e o glm (C++): animacoes por quadros-chave.
 *
 * Cada animacao e uma pasta com um .obj por quadro, exportado do Blender com a opcao
 * "Animation": prefixo0001.obj, prefixo0002.obj, ... O numero de quadros e contado sozinho.
 * Uma pose parada e um .obj so (animacao de 1 quadro), lida do mesmo jeito.
 * Cada quadro e lido com glmReadOBJ e guardado num GLManimation; o desenho usa
 * glmDrawAnimation, como no exemplo do glm. Nao ha interpolacao: o progresso de 0 a 1
 * escolhe o quadro inteiro mais proximo.
 *
 * O glm encerra o programa (exit) se faltar um arquivo; por isso cada .obj e .mtl e
 * conferido antes de chamar glmReadOBJ. Se faltar, a animacao fica vazia e o jogo segue
 * com o desenho antigo.
 */
#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "glm.h"
#include "anim.h"

typedef struct {
    const char *path;        /* quadros numerados: pasta/prefixo (sem o numero); pose: o .obj */
    int         numbered;    /* 1 = prefixo0001.obj, prefixo0002.obj...; 0 = arquivo unico */
} AnimInfo;

static const AnimInfo ANIMS[ANIM_COUNT] = {
    /* ANIM_EXEC          */ { "assets/Anims/Exec/human_low_ik",           1 },
    /* ANIM_EXEC_BAT      */ { "assets/Anims/TacoExec/human_low_ik",       1 },
    /* ANIM_EXEC_KNIFE    */ { "assets/Anims/KnifeExec/human_low_ik",      1 },
    /* POSE_DOWNED        */ { "assets/models/downed.obj",                 0 },
    /* POSE_DEAD          */ { "assets/models/dead.obj",                   0 },
    /* POSE_LEGS          */ { "assets/models/LowerBodyDefault.obj",       0 },
    /* ANIM_WALK          */ { "assets/Anims/Walk/human_low_ik",           1 },
    /* POSE_UPPER         */ { "assets/models/upperbodydefault.obj",       0 },
    /* POSE_UPPER_PISTOL  */ { "assets/models/upperbodyPistolHold.obj",    0 },
    /* POSE_UPPER_TWOHAND */ { "assets/models/upperbodyWeaponsHold.obj",   0 },
    /* POSE_UPPER_MELEE   */ { "assets/models/upperbodyKnife0001.obj",     0 },
    /* ANIM_SWING         */ { "assets/Anims/KnifeSwing/upperbodyKnife",   1 },
    /* ANIM_PUNCH_L       */ { "assets/Anims/PunchL/upperbodyPunchL",      1 },
    /* ANIM_PUNCH_R       */ { "assets/Anims/PunchR/upperbodyPunchL",      1 },
};

/* Vertices de cada mao nos modelos de corpo (ordem do .obj, contada de 0; todos os modelos
 * de corpo sao a mesma malha de 103 vertices, so a pose muda). Achados comparando as poses
 * no Blender: a mao direita e o espelho (x trocado de sinal) da esquerda. */
static const int HAND_VERTS[2][6] = {
    /* HAND_RIGHT */ { 66, 67, 68, 85, 86, 87 },
    /* HAND_LEFT  */ {  1,  0,  4, 33, 34, 32 },
};
#define UPPER_VERTS 103

#define MAX_FRAMES 240       /* limite de seguranca por animacao */

static GLManimation *anims[ANIM_COUNT];

static bool file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

/* Le um quadro; false se faltar o .obj ou o .mtl (o glm encerraria o programa). */
static bool add_frame(GLManimation *a, const char *obj)
{
    char mtl[512];
    size_t n = strlen(obj);
    GLMmodel *m;
    if (n < 4 || n >= sizeof mtl || !file_exists(obj)) return false;
    memcpy(mtl, obj, n - 3);
    strcpy(mtl + n - 3, "mtl");
    if (!file_exists(mtl)) {
        fprintf(stderr, "anim: falta %s\n", mtl);
        return false;
    }
    m = glmReadOBJ((char *)obj);
    glmFacetNormals(m);                   /* uma normal por face: visual low poly (GLM_FLAT) */
    a->models.push_back(m);
    a->keyframes++;
    return true;
}

static GLManimation *load(AnimId id)
{
    const AnimInfo *ai = &ANIMS[id];
    GLManimation *a = new GLManimation;
    char obj[512];
    int k;

    a->_id = id;
    a->name = ai->path;
    a->keyframes = 0;
    if (!ai->numbered) {
        add_frame(a, ai->path);
    } else {
        for (k = 1; k <= MAX_FRAMES; k++) {
            snprintf(obj, sizeof obj, "%s%04d.obj", ai->path, k);
            if (!add_frame(a, obj)) break;
        }
    }
    if (a->keyframes == 0) fprintf(stderr, "anim: nada lido de %s\n", ai->path);
    return a;
}

static GLManimation *get(AnimId id)
{
    GLManimation *a;
    if (id < 0 || id >= ANIM_COUNT || !(a = anims[id]) || a->keyframes == 0) return NULL;
    return a;
}

/* Quadro do progresso (0 a 1): o inteiro mais proximo, sem interpolar. */
static int frame_of(const GLManimation *a, float progress)
{
    if (progress < 0) progress = 0;
    if (progress > 1) progress = 1;
    return (int)(progress * (a->keyframes - 1) + 0.5f);
}

extern "C" void anim_init(void)
{
    for (int i = 0; i < ANIM_COUNT; i++)
        anims[i] = load((AnimId)i);
}

extern "C" int anim_draw(AnimId id, float progress)
{
    GLManimation *a = get(id);
    if (!a) return 0;
    glmDrawAnimation(a, frame_of(a, progress), GLM_FLAT);   /* sem GLM_MATERIAL: a cor vem do glColor de quem chama */
    return 1;
}

extern "C" int anim_hand(AnimId id, float progress, Hand hand, float out[3])
{
    GLManimation *a = get(id);
    const GLMmodel *m;
    int i;
    if (!a) return 0;
    m = a->models[frame_of(a, progress)];
    if (m->numvertices != UPPER_VERTS) return 0;       /* nao e um modelo de corpo */
    out[0] = out[1] = out[2] = 0;
    for (i = 0; i < 6; i++) {
        const GLfloat *v = &m->vertices[3 * (HAND_VERTS[hand][i] + 1)];   /* glm conta de 1 */
        out[0] += v[0] / 6; out[1] += v[1] / 6; out[2] += v[2] / 6;
    }
    return 1;
}
