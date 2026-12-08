/* anim.h - modelos dos personagens e animacoes por quadros-chave (um .obj por quadro),
 * lidos e desenhados com o glm (third_party/glm: Nate Robins, atualizado pelo prof.
 * Laurindo). O glm e C++; esta interface e C, implementada em anim.cpp.
 *
 * Todo personagem (jogador e inimigo) tem 2 modelos: o corpo (cintura para cima, gira com
 * a mira) e as pernas (giram com o movimento). Pose parada = animacao de 1 quadro.
 * Todos os modelos estao no mesmo espaco do Blender: de pe em y = 0, olhando para +z,
 * ~1,97 de altura; corpo e pernas se encaixam sem deslocamento. */
#ifndef ANIM_H
#define ANIM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Para uma animacao ou pose nova: um nome aqui (antes de ANIM_COUNT) e uma linha na tabela
 * ANIMS do anim.cpp (arquivo unico, ou pasta e prefixo dos quadros numerados). */
typedef enum {
    /* corpo inteiro */
    ANIM_EXEC,          /* execucao no punho (e com arma de fogo, que cai no chao) */
    ANIM_EXEC_BAT,      /* execucao com o taco */
    ANIM_EXEC_KNIFE,    /* execucao com a faca */
    POSE_DOWNED,        /* derrubado (atordoado), deitado */
    POSE_DEAD,          /* morto, deitado (so decoracao) */
    /* pernas */
    POSE_LEGS,          /* parado */
    ANIM_WALK,          /* passo (repete enquanto anda) */
    /* corpo (cintura para cima) */
    POSE_UPPER,         /* sem arma */
    POSE_UPPER_PISTOL,  /* pistola: um braco esticado */
    POSE_UPPER_TWOHAND, /* escopeta e rifle: as duas maos */
    POSE_UPPER_MELEE,   /* taco e faca */
    ANIM_SWING,         /* golpe de taco ou faca */
    ANIM_PUNCH_L,       /* soco com a mao esquerda */
    ANIM_PUNCH_R,       /* soco com a mao direita (alterna com o esquerdo) */
    ANIM_COUNT
} AnimId;

/* Mao dos modelos de corpo (cintura para cima), para segurar a arma. */
typedef enum { HAND_RIGHT, HAND_LEFT } Hand;

void anim_init(void);                      /* le todos os quadros de todas as animacoes */
/* Desenha o quadro do progresso (0 = inicio, 1 = fim). Devolve 0 se a animacao nao
 * carregou (quem chama desenha outra coisa). */
int  anim_draw(AnimId id, float progress);
/* Centro da mao no quadro do progresso, no espaco do modelo (so modelos de corpo).
 * Devolve 0 se a animacao nao carregou. */
int  anim_hand(AnimId id, float progress, Hand hand, float out[3]);

#ifdef __cplusplus
}
#endif

#endif
