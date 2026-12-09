/* platform.h - o unico lugar com diferenca entre Windows, Linux e macOS.
 *
 * Windows e Linux usam a freeglut (no Windows, a estatica de third_party/freeglut; no
 * Linux, a do sistema). O macOS usa o GLUT que ja vem no sistema, que nao tem duas funcoes
 * da freeglut que o jogo usa (glutBitmapString e glutLeaveMainLoop); elas sao feitas aqui
 * com funcoes do GLUT padrao.
 */
#ifndef PLATFORM_H
#define PLATFORM_H

#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION          /* a Apple marca o OpenGL como obsoleto, mas ele funciona */
#include <stdlib.h>
#include <GLUT/glut.h>

/* Texto: letra por letra, a partir da posicao atual (glRasterPos). */
static inline void glutBitmapString(void *font, const unsigned char *s)
{
    while (*s) glutBitmapCharacter(font, *s++);
}

/* glutBitmapLength o GLUT da Apple ja tem. */

/* O GLUT da Apple nao sai do laco principal: encerra o programa (o atexit fecha o audio). */
#define glutLeaveMainLoop() exit(0)

/* O GLUT da Apple nao entrega o Shift como tecla especial: la a camera de olhar usa a
 * tecla Q (que tambem vale nos outros sistemas). Estas constantes so fazem compilar. Valores iguais aos da freeglut. */
#ifndef GLUT_KEY_SHIFT_L
#define GLUT_KEY_SHIFT_L 0x0070
#define GLUT_KEY_SHIFT_R 0x0071
#endif

#else
#include <GL/freeglut.h>
#endif

#endif
