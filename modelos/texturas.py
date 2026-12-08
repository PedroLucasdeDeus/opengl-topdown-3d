"""texturas.py - gera as texturas do jogo em assets/textures/*.tga (TGA sem compressao, 32 bits).

Rodar (na raiz do projeto, com o Blender, que traz o numpy e le o PNG da madeira e da porta):
  "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python modelos/texturas.py

Os pisos e a parede sao CLAROS e quase cinza de proposito: o jogo multiplica pela cor da tabela
(FloorInfo em scenery.c), entao a mesma textura vira madeira escura, azulejo azul etc. so trocando a cor.
Cada textura de piso cobre exatamente 1 celula do mapa (o jogo gira a textura de cada celula
para a repeticao nao aparecer). A madeira vem do wood5.png do pacote (CC0); a porta, do pacote
DoorsAsset (CC0, "Base Color Brown").
"""
import os
import sys

import numpy as np

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAIDA = os.path.join(RAIZ, "assets", "textures")
ORIG = os.path.join(RAIZ, "modelos", "originais")
rng = np.random.default_rng(12)


def gravar_tga(nome, rgb):
    """rgb: matriz (altura, largura, 3) de 0 a 1. Escreve TGA 32 bits, origem embaixo a esquerda."""
    h, w, _ = rgb.shape
    img = (np.clip(rgb, 0, 1) * 255 + 0.5).astype(np.uint8)
    bgra = np.empty((h, w, 4), np.uint8)
    bgra[..., 0], bgra[..., 1], bgra[..., 2], bgra[..., 3] = img[..., 2], img[..., 1], img[..., 0], 255
    cab = bytearray(18)
    cab[2] = 2                                  # tipo 2: cor sem compressao
    cab[12], cab[13], cab[14], cab[15] = w & 255, w >> 8, h & 255, h >> 8
    cab[16], cab[17] = 32, 8                    # 32 bits, 8 bits de alfa, origem embaixo
    os.makedirs(SAIDA, exist_ok=True)
    with open(os.path.join(SAIDA, nome + ".tga"), "wb") as f:
        f.write(bytes(cab))
        f.write(bgra.tobytes())
    print("textura:", nome, "%dx%d" % (w, h))


def cinza(v):
    return np.repeat(v[..., None], 3, axis=2)


def ruido(n, forca, base=0.85):
    return np.clip(base + (rng.random((n, n)) - 0.5) * forca, 0, 1)


def liso():                                    # concreto: ruido fino e manchas largas
    n = 64
    v = ruido(n, 0.10, 0.88)
    grosso = np.kron(rng.random((8, 8)), np.ones((8, 8)))
    return cinza(np.clip(v - 0.06 * grosso, 0, 1))


def azulejo():                                 # 2 x 2 azulejos com junta escura e brilho
    n = 64
    v = ruido(n, 0.05, 0.93)
    for k in (0, 32):                          # juntas
        v[k:k + 2, :] = 0.45
        v[:, k:k + 2] = 0.45
    for ox in (0, 32):
        for oy in (0, 32):
            v[oy + 4:oy + 8, ox + 4:ox + 14] += 0.06     # reflexo no canto de cada azulejo
    return cinza(np.clip(v, 0, 1))


def carpete():                                 # fibras: ruido forte e granulado
    n = 64
    v = ruido(n, 0.45, 0.75)
    v *= 0.95 + 0.05 * np.sin(np.arange(n))[None, :]
    return cinza(np.clip(v, 0, 1))


def xadrez():                                  # quadros claros e escuros de 16 px, com ruido leve
    n = 64
    yy, xx = np.mgrid[0:n, 0:n]
    v = np.where(((xx // 16) + (yy // 16)) % 2 == 0, 0.95, 0.45) + (rng.random((n, n)) - 0.5) * 0.05
    return cinza(np.clip(v, 0, 1))


def pista():                                   # pista de danca: quadro com linha neon clara na borda
    n = 64
    v = np.full((n, n), 0.55) + (rng.random((n, n)) - 0.5) * 0.06
    v[:3, :] = v[-3:, :] = 1.0
    v[:, :3] = v[:, -3:] = 1.0
    v[14:50, 14:50] -= 0.12
    return cinza(np.clip(v, 0, 1))


def parede():                                  # tijolos: 4 fiadas de 2 tijolos, juntas claras
    n = 64
    v = ruido(n, 0.14, 0.78)
    for fiada in range(4):
        y0 = fiada * 16
        v[y0:y0 + 2, :] = 0.95                                  # junta horizontal
        deslocamento = 0 if fiada % 2 == 0 else 16
        for x0 in (deslocamento, deslocamento + 32):
            v[y0:y0 + 16, x0 % n:x0 % n + 2] = 0.95            # junta vertical
    return cinza(np.clip(v, 0, 1))


def do_png(caminho, tamanho):
    """Le um PNG pelo Blender, reduz e devolve (h, w, 3) de 0 a 1 em valores de tela (sem conversao de cor)."""
    import bpy
    img = bpy.data.images.load(caminho)
    img.colorspace_settings.name = "Non-Color"
    img.scale(tamanho, tamanho)
    w, h = img.size
    arr = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(arr)
    return arr.reshape(h, w, 4)[..., :3]


if __name__ == "__main__":
    for nome, f in (("liso", liso), ("azulejo", azulejo), ("carpete", carpete), ("xadrez", xadrez),
                    ("pista", pista), ("parede", parede)):
        gravar_tga(nome, f())
    # madeira: o pacote traz uma textura de 512 px que se repete; fica em tons de cinza claro
    mad = do_png(os.path.join(ORIG, "moveis", "wood5.png"), 128)
    lum = mad @ np.array([0.30, 0.59, 0.11])
    lum = (lum - lum.min()) / (lum.max() - lum.min())          # estica o contraste
    gravar_tga("madeira", cinza(0.55 + 0.45 * lum))
    # porta: o atlas "Base Color Brown" (madeira) do pacote de portas, reduzido para 512 px
    gravar_tga("porta", do_png(os.path.join(ORIG, "portas", "DoorSet_Base Color Brown.png"), 512))
