/* texture.c - leitor de imagens TGA sem compressao (24 ou 32 bits), sem OpenGL.
 * Devolve pixels RGBA com a primeira linha embaixo (ordem do glTexImage2D), num buffer
 * estatico que vale ate a proxima chamada. A textura em si e criada no render.c. */
#include <stdio.h>
#include "game.h"

/* Buffer unico, reaproveitado a cada imagem lida (por isso o limite TEX_MAX_SIDE). */
static unsigned char pixels[TEX_MAX_SIDE * TEX_MAX_SIDE * 4];

/* Le o arquivo. Cabecalho do TGA (h): h[0] = tamanho do campo de identificacao, h[1] = tem paleta,
 * h[2] = tipo da imagem (2 = cor verdadeira), h[12..15] = largura e altura, h[16] = bits por pixel,
 * h[17] = descritor (bit 5 = linhas de cima para baixo). w, ht = largura e altura; bytes = por pixel. */
int tga_load(const char *path, TexImage *out)
{
    unsigned char h[18];
    int w, ht, bpp, bytes, topFirst, x, y;
    FILE *f = fopen(path, "rb");

    if (!f) return 0;
    if (fread(h, 1, 18, f) != 18 || h[1] != 0 || h[2] != 2) { fclose(f); return 0; }   /* so tipo 2, sem paleta */
    w = h[12] | (h[13] << 8);
    ht = h[14] | (h[15] << 8);
    bpp = h[16];
    if (w <= 0 || ht <= 0 || w > TEX_MAX_SIDE || ht > TEX_MAX_SIDE || (bpp != 24 && bpp != 32)) { fclose(f); return 0; }
    bytes = bpp / 8;
    topFirst = (h[17] & 0x20) != 0;              /* bit 5: a primeira linha do arquivo e a de cima */
    if (h[0] && fseek(f, h[0], SEEK_CUR) != 0) { fclose(f); return 0; }   /* pula o campo de identificacao */

    for (y = 0; y < ht; y++) {
        int row = topFirst ? ht - 1 - y : y;     /* guarda de baixo para cima */
        unsigned char *dst = &pixels[(size_t)row * w * 4];
        for (x = 0; x < w; x++) {
            unsigned char px[4] = { 0, 0, 0, 255 };
            if (fread(px, 1, (size_t)bytes, f) != (size_t)bytes) { fclose(f); return 0; }
            dst[x * 4 + 0] = px[2];              /* o arquivo guarda B, G, R (e A) */
            dst[x * 4 + 1] = px[1];
            dst[x * 4 + 2] = px[0];
            dst[x * 4 + 3] = bytes == 4 ? px[3] : 255;
        }
    }
    fclose(f);
    out->w = w;
    out->h = ht;
    out->rgba = pixels;
    return 1;
}
