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


if __name__ == "__main__":
    for fazer in (mesa, balcao, caixas, sofa, estante):
        print("gerado:", fazer().exportar())
