/* anim.h - animacoes por quadros-chave (um .obj por quadro), lidas e desenhadas com o glm
 * (third_party/glm: Nate Robins, atualizado pelo prof. Laurindo). O glm e C++; esta
 * interface e C, implementada em anim.cpp. */
#ifndef ANIM_H
#define ANIM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Para uma animacao nova: um nome aqui (antes de ANIM_COUNT) e uma linha na tabela ANIMS
 * do anim.cpp (pasta e prefixo dos arquivos). */
typedef enum {
    ANIM_EXEC,          /* execucao no punho (e com arma de fogo, que cai no chao) */
    ANIM_EXEC_BAT,      /* execucao com o taco */
    ANIM_EXEC_KNIFE,    /* execucao com a faca */
    ANIM_COUNT
} AnimId;

void anim_init(void);                      /* le todos os quadros de todas as animacoes */
/* Desenha o quadro do progresso (0 = inicio, 1 = fim). Devolve 0 se a animacao nao
 * carregou (quem chama desenha outra coisa). */
int  anim_draw(AnimId id, float progress);

#ifdef __cplusplus
}
#endif

#endif
