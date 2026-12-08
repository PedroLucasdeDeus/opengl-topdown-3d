"""moveis.py - gera os moveis low poly em assets/models/*.obj.

Rodar (na raiz do projeto):
  "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python modelos/moveis.py

Cada funcao monta um movel com as medidas da tabela PROPS do scenery.c (1 unidade = 1 celula)
e a frente em -Y (no jogo, a frente aponta para a camera). Uma celula tem 1,0 de lado.
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import Modelo, cor


def mesa():
    m = Modelo("mesa")
    tampo = cor("mesa_tampo", 0.62, 0.42, 0.22)
    perna = cor("mesa_perna", 0.40, 0.27, 0.14)
    m.caixa(0, 0, 0.67, 0.90, 0.90, 0.08, tampo)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.caixa(sx * 0.37, sy * 0.37, 0, 0.08, 0.08, 0.67, perna)
    return m


def balcao():
    m = Modelo("balcao")
    corpo = cor("balcao_corpo", 0.55, 0.57, 0.65)
    tampo = cor("balcao_tampo", 0.82, 0.84, 0.88)
    porta = cor("balcao_porta", 0.38, 0.40, 0.48)
    puxa = cor("balcao_puxador", 0.92, 0.88, 0.60)
    m.caixa(0, 0, 0, 0.92, 0.92, 0.84, corpo)
    m.caixa(0, 0, 0.84, 1.00, 1.00, 0.06, tampo)
    for sx in (-1, 1):
        m.caixa(sx * 0.22, -0.465, 0.08, 0.38, 0.02, 0.64, porta)
        m.caixa(sx * 0.06, -0.485, 0.45, 0.03, 0.02, 0.12, puxa)
    return m


def caixas():
    m = Modelo("caixas")
    a = cor("caixa_a", 0.66, 0.48, 0.27)
    b = cor("caixa_b", 0.58, 0.42, 0.23)
    c = cor("caixa_c", 0.72, 0.54, 0.31)
    fita = cor("caixa_fita", 0.42, 0.30, 0.16)
    m.caixa(-0.18, -0.12, 0.00, 0.50, 0.50, 0.40, a, rz=10)
    m.caixa(0.22, 0.20, 0.00, 0.42, 0.42, 0.34, b, rz=-18)
    m.caixa(-0.15, -0.10, 0.40, 0.34, 0.34, 0.30, c, rz=25)
    m.caixa(0.22, 0.20, 0.34, 0.08, 0.42, 0.01, fita, rz=-18)
    m.caixa(-0.15, -0.10, 0.70, 0.08, 0.34, 0.01, fita, rz=25)
    return m


def sofa():
    m = Modelo("sofa")
    base = cor("sofa_base", 0.42, 0.09, 0.23)
    almof = cor("sofa_almofada", 0.66, 0.18, 0.38)
    encosto = cor("sofa_encosto", 0.50, 0.12, 0.28)
    braco = cor("sofa_braco", 0.46, 0.10, 0.25)
    m.caixa(0, 0, 0, 0.95, 0.85, 0.28, base)
    m.caixa(0, 0.34, 0.28, 0.95, 0.17, 0.32, encosto)
    for sx in (-1, 1):
        m.caixa(sx * 0.19, -0.08, 0.28, 0.30, 0.58, 0.12, almof)
        m.caixa(sx * 0.19, 0.25, 0.40, 0.30, 0.12, 0.20, almof)
        m.caixa(sx * 0.41, -0.05, 0.28, 0.13, 0.75, 0.17, braco)
    return m


def estante():
    m = Modelo("estante")
    madeira = cor("estante_madeira", 0.42, 0.28, 0.16)
    fundo = cor("estante_fundo", 0.30, 0.20, 0.11)
    livros = [cor("livro_vermelho", 0.75, 0.20, 0.25), cor("livro_azul", 0.20, 0.35, 0.70),
              cor("livro_verde", 0.25, 0.60, 0.35), cor("livro_amarelo", 0.85, 0.70, 0.20),
              cor("livro_roxo", 0.55, 0.30, 0.70)]
    for sx in (-1, 1):
        m.caixa(sx * 0.475, 0, 0, 0.05, 0.50, 1.30, madeira)
    m.caixa(0, 0.225, 0, 1.00, 0.05, 1.30, fundo)
    m.caixa(0, 0, 1.25, 1.00, 0.50, 0.05, madeira)
    rnd = random.Random(7)                      # livros sempre iguais a cada geracao
    for z in (0.0, 0.32, 0.62, 0.92):
        m.caixa(0, 0, z, 0.90, 0.46, 0.04, madeira)
        x = -0.40
        while x < 0.38:
            if rnd.random() < 0.8:
                h = rnd.uniform(0.16, 0.26)
                m.caixa(x + 0.035, 0.02, z + 0.04, 0.07, 0.30, h, rnd.choice(livros))
            x += 0.075
    return m


# ---- Pecas que nenhum pacote tinha (cozinha, banheiro e boate): feitas aqui, no mesmo estilo grosso ----

def geladeira():
    m = Modelo("geladeira")
    corpo = cor("gel_corpo", 0.86, 0.90, 0.92)
    linha = cor("gel_linha", 0.55, 0.60, 0.64)
    puxa = cor("gel_puxador", 0.35, 0.38, 0.42)
    m.caixa(0, 0, 0, 0.88, 0.80, 1.40, corpo)
    m.caixa(0, -0.405, 0.88, 0.88, 0.01, 0.03, linha)          # divisao entre freezer e porta
    m.caixa(0.32, -0.42, 1.00, 0.05, 0.03, 0.28, puxa)
    m.caixa(0.32, -0.42, 0.45, 0.05, 0.03, 0.34, puxa)
    return m


def fogao():
    m = Modelo("fogao")
    corpo = cor("fog_corpo", 0.26, 0.26, 0.30)
    tampo = cor("fog_tampo", 0.15, 0.15, 0.18)
    boca = cor("fog_boca", 0.05, 0.05, 0.06)
    porta = cor("fog_porta", 0.36, 0.38, 0.44)
    m.caixa(0, 0, 0, 0.88, 0.80, 0.82, corpo)
    m.caixa(0, 0, 0.82, 0.88, 0.80, 0.04, tampo)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.cone(sx * 0.21, sy * 0.19, 0.86, 0.13, 0.11, 0.02, boca, lados=8)
    m.caixa(0, -0.405, 0.12, 0.66, 0.01, 0.46, porta)
    m.caixa(0, -0.42, 0.62, 0.50, 0.03, 0.04, tampo)
    return m


def pia():
    m = Modelo("pia")
    corpo = cor("pia_corpo", 0.80, 0.86, 0.92)
    cuba = cor("pia_cuba", 0.45, 0.52, 0.60)
    torn = cor("pia_torneira", 0.70, 0.72, 0.76)
    m.caixa(0, 0, 0, 0.78, 0.76, 0.78, corpo)
    m.caixa(0, 0, 0.78, 0.78, 0.76, 0.07, corpo)
    m.caixa(0, -0.02, 0.84, 0.52, 0.40, 0.02, cuba)
    m.caixa(0, 0.28, 0.85, 0.05, 0.05, 0.14, torn)
    m.caixa(0, 0.21, 0.97, 0.05, 0.14, 0.04, torn)
    return m


def vaso():
    m = Modelo("vaso")
    louca = cor("vaso_louca", 0.92, 0.94, 0.96)
    sombra = cor("vaso_sombra", 0.62, 0.68, 0.74)
    m.cone(0, -0.05, 0, 0.20, 0.27, 0.34, louca, lados=8)
    m.cone(0, -0.05, 0.34, 0.27, 0.27, 0.05, louca, lados=8)
    m.cone(0, -0.05, 0.39, 0.19, 0.19, 0.01, sombra, lados=8)
    m.caixa(0, 0.22, 0.20, 0.36, 0.16, 0.30, louca)
    m.caixa(0, 0.22, 0.50, 0.38, 0.18, 0.04, sombra)
    return m


def banheira():
    m = Modelo("banheira")
    louca = cor("ban_louca", 0.86, 0.92, 0.96)
    fundo = cor("ban_fundo", 0.55, 0.72, 0.84)
    m.caixa(0, 0, 0, 0.92, 0.92, 0.12, louca)
    m.caixa(0, -0.43, 0.12, 0.92, 0.08, 0.40, louca)
    m.caixa(0, 0.43, 0.12, 0.92, 0.08, 0.40, louca)
    m.caixa(-0.43, 0, 0.12, 0.08, 0.80, 0.40, louca)
    m.caixa(0.43, 0, 0.12, 0.08, 0.80, 0.40, louca)
    m.caixa(0, 0, 0.12, 0.78, 0.78, 0.02, fundo)
    return m


def caixa_de_som():
    m = Modelo("caixadesom")
    corpo = cor("som_corpo", 0.14, 0.12, 0.22)
    cone_c = cor("som_cone", 0.30, 0.28, 0.42)
    aro = cor("som_aro", 0.70, 0.20, 0.60)
    m.caixa(0, 0, 0, 0.84, 0.70, 1.30, corpo)
    # dois falantes na frente (-Y): aro rosa com o cone escuro por dentro
    m.caixa(0, -0.355, 0.10, 0.50, 0.02, 0.50, aro)
    m.caixa(0, -0.365, 0.16, 0.38, 0.02, 0.38, cone_c)
    m.caixa(0, -0.355, 0.75, 0.36, 0.02, 0.36, aro)
    m.caixa(0, -0.365, 0.80, 0.26, 0.02, 0.26, cone_c)
    return m


if __name__ == "__main__":
    # mesa, sofa, estante e caixas agora vem do pacote (modelos/converter.py); aqui so o que nao havia
    for fazer in (balcao, geladeira, fogao, pia, vaso, banheira, caixa_de_som):
        print("gerado:", fazer().exportar())
