/* model.c - leitor (parser) de modelos .obj, sem OpenGL.
 *
 * Aceita v, vn, vt, f (com mais de 3 pontos vira leque de triangulos), usemtl e mtllib
 * (newmtl, Kd e map_Kd). Cada modelo vira uma lista de triangulos; o render.c a guarda em
 * uma display list. Buffers estaticos: passou do limite, o arquivo e recusado.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

#define MAX_VERTS  12000
#define MAX_MATS   96

typedef struct { char name[40]; float kd[3]; char map[96]; } Material;

/* Tabelas do arquivo sendo lido: no .obj as faces apontam para vertices, normais e uv por indice
 * (a partir de 1), entao tudo e guardado antes e depois copiado triangulo a triangulo para o ModelData. */
static float    verts[MAX_VERTS][3];
static float    norms[MAX_VERTS][3];
static float    uvs[MAX_VERTS][2];
static Material mats[MAX_MATS];

/* Copia para 'out' a pasta do caminho (ate a ultima barra, '/' ou '\\'), para achar o .mtl e a textura ao lado. */
static void dir_of(const char *path, char *out, int n)
{
    const char *s = strrchr(path, '/');
    const char *b = strrchr(path, '\\');
    int len;
    if (b && (!s || b > s)) s = b;
    len = s ? (int)(s - path) + 1 : 0;
    if (len >= n) len = n - 1;
    memcpy(out, path, (size_t)len);
    out[len] = '\0';
}

/* Le o .mtl: para cada material, a cor chapada (Kd) e o arquivo de textura (map_Kd, relativo a pasta do
 * .obj). Devolve quantos materiais leu; sem Kd, a cor padrao e cinza 0.7. */
static int load_mtl(const char *path, const char *dir, Material *m, int max)
{
    FILE *f = fopen(path, "r");
    char line[256];
    int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "newmtl ", 7) == 0 && n < max) {
            sscanf(line + 7, "%39s", m[n].name);
            m[n].kd[0] = m[n].kd[1] = m[n].kd[2] = 0.7f;
            m[n].map[0] = '\0';
            n++;
        } else if (strncmp(line, "map_Kd ", 7) == 0 && n > 0) {
            char name[90];
            if (sscanf(line + 7, "%89s", name) == 1) snprintf(m[n - 1].map, sizeof m[n - 1].map, "%.40s%.50s", dir, name);
        } else if (strncmp(line, "Kd ", 3) == 0 && n > 0) {
            sscanf(line + 3, "%f %f %f", &m[n - 1].kd[0], &m[n - 1].kd[1], &m[n - 1].kd[2]);
        }
    }
    fclose(f);
    return n;
}

/* Le um ponto de face: "v", "v/vt", "v//vn" ou "v/vt/vn" (indices a partir de 1; 0 = ausente).
 * Devolve onde parou, para ler o proximo ponto da mesma linha. */
static const char *face_index(const char *s, int *vi, int *ti, int *ni)
{
    char *end;
    *vi = (int)strtol(s, &end, 10);
    *ti = 0;
    *ni = 0;
    if (*end == '/') {
        end++;
        if (*end != '/') *ti = (int)strtol(end, &end, 10);
        if (*end == '/') *ni = (int)strtol(end + 1, &end, 10);
    }
    return end;
}

/* Le o .obj para 'out'. nv, nn, nt, nm = quantos vertices, normais, uv e materiais ja lidos;
 * cur = material em uso (usemtl), -1 = nenhum. min e max formam a caixa que envolve o modelo (o render.c a
 * usa para escalar e posicionar). */
int model_parse(const char *path, ModelData *out)
{
    FILE *f = fopen(path, "r");
    char line[512], dir[256], mtlPath[512];
    int nv = 0, nn = 0, nt = 0, nm = 0, cur = -1;
    int i;

    if (!f) return 0;
    memset(out, 0, sizeof *out);
    dir_of(path, dir, sizeof dir);
    out->min[0] = out->min[1] = out->min[2] = 1e30f;
    out->max[0] = out->max[1] = out->max[2] = -1e30f;

    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "mtllib ", 7) == 0) {
            char name[200];
            if (sscanf(line + 7, "%199s", name) == 1) {
                snprintf(mtlPath, sizeof mtlPath, "%s%s", dir, name);
                nm = load_mtl(mtlPath, dir, mats, MAX_MATS);
            }
        } else if (strncmp(line, "usemtl ", 7) == 0) {
            char name[40];
            cur = -1;
            if (sscanf(line + 7, "%39s", name) == 1)
                for (i = 0; i < nm; i++)
                    if (strcmp(mats[i].name, name) == 0) { cur = i; break; }
        } else if (strncmp(line, "v ", 2) == 0) {
            if (nv >= MAX_VERTS) { fclose(f); return 0; }
            sscanf(line + 2, "%f %f %f", &verts[nv][0], &verts[nv][1], &verts[nv][2]);
            for (i = 0; i < 3; i++) {
                if (verts[nv][i] < out->min[i]) out->min[i] = verts[nv][i];
                if (verts[nv][i] > out->max[i]) out->max[i] = verts[nv][i];
            }
            nv++;
        } else if (strncmp(line, "vt ", 3) == 0) {
            if (nt >= MAX_VERTS) { fclose(f); return 0; }
            sscanf(line + 3, "%f %f", &uvs[nt][0], &uvs[nt][1]);
            nt++;
        } else if (strncmp(line, "vn ", 3) == 0) {
            if (nn >= MAX_VERTS) { fclose(f); return 0; }
            sscanf(line + 3, "%f %f %f", &norms[nn][0], &norms[nn][1], &norms[nn][2]);
            nn++;
        } else if (strncmp(line, "f ", 2) == 0) {
            int vi[32], ti[32], ni[32], k = 0;     /* indices de vertice, uv e normal dos k pontos da face */
            const char *s = line + 2;
            while (k < 32) {
                while (*s == ' ' || *s == '\t') s++;
                if (*s == '\0' || *s == '\n' || *s == '\r') break;
                s = face_index(s, &vi[k], &ti[k], &ni[k]);
                k++;
            }
            for (i = 1; i + 1 < k; i++) {                 /* triangulariza: face de k pontos = leque 0,i,i+1 */
                int idx[3] = { 0, i, i + 1 }, c;
                if (out->tris >= MODEL_MAX_TRIS) { fclose(f); return 0; }
                for (c = 0; c < 3; c++) {
                    /* a, b, u = vertice, normal e uv; o .obj conta de 1, o C de 0 */
                    int a = vi[idx[c]] - 1, b = ni[idx[c]] - 1, u = ti[idx[c]] - 1;
                    if (a < 0 || a >= nv) { fclose(f); return 0; }
                    memcpy(&out->pos[out->tris][c * 3], verts[a], sizeof verts[a]);
                    if (u >= 0 && u < nt) { out->uv[out->tris][c * 2] = uvs[u][0]; out->uv[out->tris][c * 2 + 1] = uvs[u][1]; }
                    if (b >= 0 && b < nn) memcpy(&out->nor[out->tris][c * 3], norms[b], sizeof norms[b]);
                    else { out->nor[out->tris][c * 3] = 0;   /* sem normal: aponta para cima */ out->nor[out->tris][c * 3 + 1] = 1; out->nor[out->tris][c * 3 + 2] = 0; }
                }
                if (cur >= 0 && mats[cur].map[0] && !out->texture[0])
                    snprintf(out->texture, sizeof out->texture, "%s", mats[cur].map);   /* um .tga por modelo */
                if (cur >= 0) memcpy(out->col[out->tris], mats[cur].kd, sizeof mats[cur].kd);
                else { out->col[out->tris][0] = out->col[out->tris][1] = out->col[out->tris][2] = 0.7f; }
                out->tris++;
            }
        }
    }
    fclose(f);
    return out->tris > 0;
}
