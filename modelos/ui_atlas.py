"""ui_atlas.py - gera o spritesheet da interface (assets/textures/ui.tga). Python puro, sem bibliotecas.

Rodar (na raiz do projeto):  python modelos/ui_atlas.py [previa.png]
Tudo e silhueta BRANCA com transparencia: o jogo pinta cada sprite com glColor (rosa, ciano, amarelo...)
e desenha uma copia preta deslocada para a sombra, como na interface do Hotline Miami.

Disposicao do atlas (256 x 256 px, origem no canto de cima a esquerda):
  y   0..47  : fonte 5x7 em celulas de 8x8, ASCII 32..127 (16 colunas); o desenho ocupa o canto 5x7
  y  64..95  : icones de 32x32: punho, taco, faca, pistola, escopeta, rifle, esquiva, caveira
  y  96..127 : icones de 32x32: mira, seta, bala
  y 128..159 : fonte de EXIBICAO (titulos, placar, botoes): a mesma 5x7, inclinada (italico),
               celulas de 10x8, ASCII 32..127 (25 colunas); o desenho ocupa o canto 9x7
O ui.c (src/) tem as mesmas coordenadas: ao mudar o desenho aqui, o desenho do jogo muda sozinho;
ao mudar a POSICAO, mude tambem a tabela do ui.c.
"""
import os
import struct
import sys
import zlib

W, H = 256, 256
px = [[0] * W for _ in range(H)]          # alfa 0..255


def put(x, y, a=255):
    if 0 <= x < W and 0 <= y < H:
        px[y][x] = a


def rect(x0, y0, x1, y1, a=255):          # inclusivo nos dois cantos
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            put(x, y, a)


def line(x0, y0, x1, y1, r0=1, r1=None):  # pincel quadrado; o raio pode crescer ao longo da linha
    r1 = r0 if r1 is None else r1
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(n + 1):
        t = i / n
        x = round(x0 + (x1 - x0) * t)
        y = round(y0 + (y1 - y0) * t)
        r = round(r0 + (r1 - r0) * t)
        rect(x - r, y - r, x + r, y + r)


# ---------------------------------------------------------------- fonte 5x7
GLYPHS = {
    'A': [".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    'B': ["####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."],
    'C': [".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."],
    'D': ["####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."],
    'E': ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
    'F': ["#####", "#....", "#....", "####.", "#....", "#....", "#...."],
    'G': [".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."],
    'H': ["#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    'I': [".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."],
    'J': ["..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."],
    'K': ["#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"],
    'L': ["#....", "#....", "#....", "#....", "#....", "#....", "#####"],
    'M': ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"],
    'N': ["#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"],
    'O': [".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    'P': ["####.", "#...#", "#...#", "####.", "#....", "#....", "#...."],
    'Q': [".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"],
    'R': ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
    'S': [".####", "#....", "#....", ".###.", "....#", "....#", "####."],
    'T': ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    'U': ["#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    'V': ["#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."],
    'W': ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    'X': ["#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"],
    'Y': ["#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."],
    'Z': ["#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"],
    '0': [".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."],
    '1': ["..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."],
    '2': [".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"],
    '3': ["#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."],
    '4': ["...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."],
    '5': ["#####", "#....", "####.", "....#", "....#", "#...#", ".###."],
    '6': ["..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."],
    '7': ["#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."],
    '8': [".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."],
    '9': [".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."],
    '!': ["..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."],
    '?': [".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."],
    '.': [".....", ".....", ".....", ".....", ".....", ".##..", ".##.."],
    ',': [".....", ".....", ".....", ".....", "..#..", "..#..", ".#..."],
    ':': [".....", "..#..", ".....", ".....", ".....", "..#..", "....."],
    '-': [".....", ".....", ".....", "#####", ".....", ".....", "....."],
    '+': [".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."],
    '/': ["....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."],
    '>': [".....", "#....", ".#...", "..#..", ".#...", "#....", "....."],
    '<': [".....", "....#", "...#.", "..#..", "...#.", "....#", "....."],
    '(': ["...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."],
    ')': [".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."],
    '%': ["##..#", "##.#.", "...#.", "..#..", ".#...", ".#.##", "#..##"],
    '=': [".....", ".....", "#####", ".....", "#####", ".....", "....."],
    '_': [".....", ".....", ".....", ".....", ".....", ".....", "#####"],
    '[': [".###.", ".#...", ".#...", ".#...", ".#...", ".#...", ".###."],
    ']': [".###.", "...#.", "...#.", "...#.", "...#.", "...#.", ".###."],
    "'": ["..#..", "..#..", ".#...", ".....", ".....", ".....", "....."],
    '*': [".....", "#.#.#", ".###.", "#####", ".###.", "#.#.#", "....."],
}
for code in range(32, 128):
    ch = chr(code)
    rows = GLYPHS.get(ch)
    if not rows:
        continue
    cx, cy = ((code - 32) % 16) * 8, ((code - 32) // 16) * 8
    for j, row in enumerate(rows):
        for i, c in enumerate(row):
            if c == '#':
                put(cx + i, cy + j)

# ---------------------------------------------------------------- fonte de exibicao (negrito + italico)
# Sai da propria 5x7: cada linha desliza para a direita
# quanto mais perto do topo (italico leve: 0 px embaixo, 2 px em cima). Um desenho so, dois estilos.
DISP_X0, DISP_Y0, DISP_CW, DISP_CH, DISP_COLS = 0, 128, 10, 8, 25
for code in range(32, 128):
    rows = GLYPHS.get('O' if chr(code) == '0' else chr(code))   # 0 oval: com a diagonal ele se lia como 8
    if not rows:
        continue
    i = code - 32
    cx, cy = DISP_X0 + (i % DISP_COLS) * DISP_CW, DISP_Y0 + (i // DISP_COLS) * DISP_CH
    for j, row in enumerate(rows):
        shift = (6 - j) // 3
        for k, c in enumerate(row):
            if c == '#':
                put(cx + k + shift, cy + j)

# ---------------------------------------------------------------- icones 32x32


def cell(n):                               # canto de cima a esquerda do icone n
    if n < 8:
        return n * 32, 64
    return (n - 8) * 32, 96


def hole(x0, y0, x1, y1):
    rect(x0, y0, x1, y1, 0)


# 0 punho
ox, oy = cell(0)
rect(ox + 8, oy + 12, ox + 25, oy + 26)
for fx in (8, 13, 18, 23):                  # quatro dedos
    rect(ox + fx, oy + 5 + (1 if fx in (8, 23) else 0), ox + fx + 3, oy + 13)
rect(ox + 3, oy + 15, ox + 8, oy + 21)       # polegar
rect(ox + 10, oy + 26, ox + 23, oy + 30)     # punho
for fx in (12, 17, 22):                      # frestas entre os dedos
    rect(ox + fx, oy + 6, ox + fx, oy + 11, 0)
# 1 taco
ox, oy = cell(1)
line(ox + 5, oy + 27, ox + 24, oy + 8, 1, 4)
rect(ox + 2, oy + 27, ox + 7, oy + 30)       # cabo
# 2 faca
ox, oy = cell(2)
line(ox + 11, oy + 21, ox + 27, oy + 5, 3, 0)    # lamina afinando
line(ox + 3, oy + 29, ox + 10, oy + 22, 2, 2)    # cabo
line(ox + 8, oy + 17, ox + 15, oy + 24, 1, 1)    # guarda
# 3 pistola
ox, oy = cell(3)
rect(ox + 5, oy + 9, ox + 27, oy + 15)       # ferrolho
rect(ox + 27, oy + 10, ox + 30, oy + 13)     # cano
rect(ox + 7, oy + 16, ox + 13, oy + 27)      # empunhadura
rect(ox + 14, oy + 16, ox + 19, oy + 19)     # guarda-mato
hole(ox + 14, oy + 16, ox + 16, oy + 17)
rect(ox + 8, oy + 7, ox + 9, oy + 8)         # mira
# 4 escopeta
ox, oy = cell(4)
rect(ox + 1, oy + 11, ox + 22, oy + 13)      # cano
rect(ox + 3, oy + 14, ox + 14, oy + 16)      # fuste
rect(ox + 18, oy + 11, ox + 27, oy + 17)     # culatra
rect(ox + 26, oy + 13, ox + 31, oy + 23)     # coronha
rect(ox + 20, oy + 18, ox + 24, oy + 21)     # gatilho
# 5 rifle
ox, oy = cell(5)
rect(ox + 1, oy + 12, ox + 16, oy + 13)      # cano
rect(ox + 14, oy + 10, ox + 27, oy + 17)     # corpo
rect(ox + 17, oy + 18, ox + 21, oy + 26)     # carregador
rect(ox + 26, oy + 11, ox + 31, oy + 20)     # coronha
rect(ox + 7, oy + 9, ox + 9, oy + 11)        # mira
rect(ox + 22, oy + 18, ox + 24, oy + 21)     # gatilho
# 6 esquiva: dois chevrons >>
ox, oy = cell(6)
for dx in (3, 14):
    line(ox + dx, oy + 5, ox + dx + 10, oy + 16, 1, 1)
    line(ox + dx + 10, oy + 16, ox + dx, oy + 27, 1, 1)
# 7 caveira
ox, oy = cell(7)
rect(ox + 7, oy + 5, ox + 24, oy + 20)
rect(ox + 6, oy + 8, ox + 25, oy + 17)
rect(ox + 10, oy + 20, ox + 21, oy + 27)
hole(ox + 10, oy + 11, ox + 14, oy + 15)     # olhos
hole(ox + 17, oy + 11, ox + 21, oy + 15)
hole(ox + 15, oy + 16, ox + 16, oy + 18)     # nariz
for tx in (13, 16, 19):                      # dentes
    hole(ox + tx, oy + 23, ox + tx, oy + 27)
# 8 mira
ox, oy = cell(8)
for y in range(32):
    for x in range(32):
        d2 = (x - 15.5) ** 2 + (y - 15.5) ** 2
        if 7.0 ** 2 <= d2 <= 9.2 ** 2:
            put(ox + x, oy + y)
rect(ox + 15, oy + 1, ox + 16, oy + 7)
rect(ox + 15, oy + 24, ox + 16, oy + 30)
rect(ox + 1, oy + 15, ox + 7, oy + 16)
rect(ox + 24, oy + 15, ox + 30, oy + 16)
rect(ox + 15, oy + 15, ox + 16, oy + 16)
# 9 seta (triangulo para a direita)
ox, oy = cell(9)
for y in range(6, 27):
    half = 10 - abs(y - 16)
    rect(ox + 8, oy + y, ox + 8 + half * 2, oy + y)
# 10 bala
ox, oy = cell(10)
rect(ox + 12, oy + 10, ox + 19, oy + 27)
rect(ox + 13, oy + 6, ox + 18, oy + 10)
rect(ox + 14, oy + 4, ox + 17, oy + 6)
rect(ox + 12, oy + 22, ox + 19, oy + 22, 0)


def tga_bytes():
    out = bytearray(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, W, H, 32, 0x28))  # 32 bits, origem em cima
    for y in range(H):
        for x in range(W):
            a = px[y][x]
            out += bytes((255, 255, 255, a))
    return bytes(out)


def png_bytes(scale=3):                      # previa ampliada: branco sobre fundo escuro
    rows = []
    for y in range(H):
        row = bytearray([0])
        for x in range(W):
            v = 30 + (225 * px[y][x]) // 255
            row += bytes((v, v, v)) * scale
        rows.extend([bytes(row)] * scale)
    raw = b"".join(rows)

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W * scale, H * scale, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    destino = os.path.join(raiz, "assets", "textures", "ui.tga")
    with open(destino, "wb") as f:
        f.write(tga_bytes())
    print("escrito", destino)
    if len(sys.argv) > 1:
        with open(sys.argv[1], "wb") as f:
            f.write(png_bytes())
        print("previa", sys.argv[1])
