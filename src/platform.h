/* platform.h - o unico lugar com diferenca entre Windows, Linux e macOS.
 *
 * Windows e Linux usam a freeglut (no Windows, a estatica de third_party/freeglut; no
 * Linux, a do sistema). O macOS usa o GLUT que ja vem no sistema, que nao tem tres funcoes
 * da freeglut que o jogo usa; elas sao feitas aqui com funcoes do GLUT padrao.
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

/* Largura do texto em pixels: soma das larguras das letras. */
static inline int glutBitmapLength(void *font, const unsigned char *s)
{
    int w = 0;
    while (*s) w += glutBitmapWidth(font, *s++);
    return w;
}

/* O GLUT da Apple nao sai do laco principal: encerra o programa (o atexit fecha o audio). */
#define glutLeaveMainLoop() exit(0)

#else
#include <GL/freeglut.h>
#endif

#endif
