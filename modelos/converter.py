"""converter.py - converte os modelos dos pacotes (CC0) para o formato que o jogo le.

Rodar (na raiz do projeto):
  "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --python modelos/converter.py

Os modelos originais ficam em modelos/originais/ (fora do Git). Para cada entrada da lista ENTRADAS:
  1. importa o .glb ou .obj;
  2. troca a textura por COR CHAPADA em cada face: le a cor da textura no centro da face (a paleta do
     pacote de moveis e uma grade de quadradinhos de cor, entao o resultado e fiel ao original);
  3. gira, escala (para caber na caixa 'alvo', em celulas do jogo) e poe a origem na base;
  4. escreve assets/models/<nome>.obj com as cores no .mtl (valores de tela, prontos para glColor).
O jogo nao precisa de biblioteca de imagem: o .obj sai com cores por material e normais por vertice.
So muda a cor ou a escala; a malha do pacote nao e alterada. Para outra cor: 'trocar'.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIG = os.path.join(RAIZ, "modelos", "originais")
SAIDA = os.path.join(RAIZ, "assets", "models")

# nome, arquivo de origem, alvo (largura X, profundidade Y, altura Z; None = livre), rot (graus, XYZ),
# origem ('base' = centro da base no chao, 'centro' = centro da caixa), kd_linear (cores do .mtl em linear),
# celula (tamanho do quadradinho da paleta em pixels, ou None), trocar ({cor antiga hex: cor nova hex}).
ENTRADAS = [
    # Moveis (pacote "low poly furniture", mabaci, CC0). X e a largura na tela, Y a profundidade, Z a altura.
    dict(nome="mesa",    arq="moveis/table.glb",    alvo=(1.90, 0.95, 0.75), celula=68),
    dict(nome="sofa",    arq="moveis/couch.glb",    alvo=(1.92, 0.95, 0.80), celula=68),
    dict(nome="cama",    arq="moveis/bed.glb",      alvo=(1.95, 0.95, 0.85), celula=68, rot=(0, 0, 90)),
    dict(nome="estante", arq="moveis/bookcase.glb", alvo=(0.95, 0.50, 1.40), celula=68),
    dict(nome="armario", arq="moveis/cabinet.glb",  alvo=(0.95, 0.50, 1.35), celula=68),
    dict(nome="caixas",  arq="moveis/box.obj",      alvo=(0.85, 0.85, 0.70), kd_linear=True),
    # Armas (taco: baseball_bat_psx; as outras: Ultimate Gun Pack, Quaternius, CC0). Comprimento ao longo de X.
    dict(nome="taco",     arq="armas/baseball_bat_psx.glb", alvo=(0.80, None, None), rot=(0, 90, 0), origem="centro"),
    dict(nome="pistola",  arq="armas/Pistol_1.obj",         alvo=(0.45, None, None), kd_linear=True, origem="centro"),
    dict(nome="escopeta", arq="armas/Shotgun_2.obj",        alvo=(0.95, None, None), kd_linear=True, origem="centro"),
    dict(nome="rifle",    arq="armas/AssaultRifle_1.obj",   alvo=(0.90, None, None), kd_linear=True, origem="centro"),
    dict(nome="faca",     arq="armas/Bayonet.obj",          alvo=(0.45, None, None), kd_linear=True, origem="centro"),
    # Porta de madeira (pacote DoorsAsset, CC0): aqui a TEXTURA e mantida (uv=True), pois a malha e uma placa
    # de 6 poligonos e todo o desenho esta no atlas assets/textures/porta.tga (gerado por texturas.py).
    # Origem na dobradica (borda esquerda), espessura centrada, como o draw_doors do render.c espera.
    dict(nome="porta", arq="portas/Gltf/DoorsAsset.gltf", objeto="Door_2", alvo=(1.0, 0.12, 1.5),
         uv=True, textura="porta.tga", origem="dobradica"),
]


def linear_para_tela(c):
    return 12.92 * c if c <= 0.0031308 else 1.055 * (c ** (1 / 2.4)) - 0.055


def importar(caminho):
    antes = set(bpy.data.objects)
    if caminho.lower().endswith((".glb", ".gltf")):
        bpy.ops.import_scene.gltf(filepath=caminho)
    else:
        bpy.ops.wm.obj_import(filepath=caminho, forward_axis="NEGATIVE_Z", up_axis="Y")
    return [o for o in bpy.data.objects if o not in antes and o.type == "MESH"]


def imagem_do_material(mat):
    if mat and mat.node_tree:
        for n in mat.node_tree.nodes:
            if n.type == "TEX_IMAGE" and n.image:
                return n.image
    return None


def cor_base(mat, kd_linear):
    c = (0.7, 0.7, 0.7)
    if mat and mat.node_tree:
        no = mat.node_tree.nodes.get("Principled BSDF")
        if no:
            v = no.inputs["Base Color"].default_value
            c = (v[0], v[1], v[2])
    elif mat:
        c = tuple(mat.diffuse_color[:3])
    if kd_linear:
        c = tuple(linear_para_tela(x) for x in c)
    return c


_cache_pixels = {}


def pixels(img):
    if img.name not in _cache_pixels:
        img.colorspace_settings.name = "Non-Color"      # valores crus da textura (os mesmos da tela)
        w, h = img.size
        arr = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(arr)
        _cache_pixels[img.name] = (arr.reshape(h, w, 4), w, h)
    return _cache_pixels[img.name]


def amostrar(img, u, v, celula):
    arr, w, h = pixels(img)
    px, py = (u % 1.0) * w, (v % 1.0) * h
    if celula:                                           # centro do quadradinho da paleta
        px = (int(px / celula) + 0.5) * celula
        py = (int(py / celula) + 0.5) * celula
    x = min(max(int(px), 0), w - 1)
    y = min(max(int(py), 0), h - 1)
    p = arr[y, x]
    return (float(p[0]), float(p[1]), float(p[2]))


def hexa(c):
    return "%02x%02x%02x" % tuple(int(round(min(max(x, 0.0), 1.0) * 255)) for x in c)


def converter(e):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _cache_pixels.clear()
    caminho = os.path.join(ORIG, e["arq"])
    objs = importar(caminho)
    if e.get("objeto"):
        objs = [o for o in objs if o.name == e["objeto"]]
    if not objs:
        print("ERRO: sem malha em", caminho)
        return
    rot = Euler([math.radians(a) for a in e.get("rot", (0, 0, 0))], "XYZ").to_matrix().to_4x4()
    triangulos = []                                      # (v0, v1, v2, n0, n1, n2, cor)
    for o in objs:
        m = rot @ o.matrix_world
        me = o.data
        uv = me.uv_layers.active.data if me.uv_layers.active else None
        nm = m.to_3x3().inverted_safe().transposed()
        for p in me.polygons:
            mat = me.materials[p.material_index] if p.material_index < len(me.materials) else None
            img = imagem_do_material(mat)
            if e.get("uv"):                              # mantem a textura: cor branca e coordenadas UV
                cor = (1.0, 1.0, 1.0)
            elif img and uv:
                us = [uv[li].uv for li in p.loop_indices]
                cor = amostrar(img, sum(t.x for t in us) / len(us), sum(t.y for t in us) / len(us), e.get("celula"))
            else:
                cor = cor_base(mat, e.get("kd_linear", False))
            trocas = e.get("trocar", {})
            cor = tuple(int(trocas.get(hexa(cor), hexa(cor))[i:i + 2], 16) / 255 for i in (0, 2, 4))
            li = list(p.loop_indices)
            for k in range(1, len(li) - 1):              # leque: poligono vira triangulos
                tri = (li[0], li[k], li[k + 1])
                vs = [m @ me.vertices[me.loops[i].vertex_index].co for i in tri]
                ns = [(nm @ me.corner_normals[i].vector).normalized() for i in tri]
                tc = [tuple(uv[i].uv) for i in tri] if (e.get("uv") and uv) else None
                triangulos.append((vs, ns, cor, tc))

    todos = [v for t in triangulos for v in t[0]]
    mn = Vector((min(v.x for v in todos), min(v.y for v in todos), min(v.z for v in todos)))
    mx = Vector((max(v.x for v in todos), max(v.y for v in todos), max(v.z for v in todos)))
    dim = mx - mn
    alvo = e["alvo"]
    if any(a is None for a in alvo):                     # escala uniforme pelos eixos informados
        s = min(alvo[i] / dim[i] for i in range(3) if alvo[i] is not None)
        esc = Vector((s, s, s))
    else:                                                # encaixa na caixa, eixo por eixo
        esc = Vector((alvo[i] / dim[i] for i in range(3)))
    cx, cy = (mn.x + mx.x) / 2, (mn.y + mx.y) / 2
    cz = mn.z if e.get("origem", "base") in ("base", "dobradica") else (mn.z + mx.z) / 2
    if e.get("origem") == "dobradica":
        cx = mn.x                                        # dobradica na borda esquerda

    # escreve o .obj (Y para cima, frente em +Z: x, z, -y) e o .mtl
    nome = e["nome"]
    os.makedirs(SAIDA, exist_ok=True)
    mats, vv, nn, faces = {}, {}, {}, []
    tcs, quer_uv = {}, bool(e.get("uv"))
    for vs, ns, cor, tc in triangulos:
        mid = mats.setdefault(hexa(cor), len(mats))
        idx = []
        for j, (v, n) in enumerate(zip(vs, ns)):
            p = ((v.x - cx) * esc.x, (v.z - cz) * esc.z, -(v.y - cy) * esc.y)
            q = Vector((n.x / esc.x, n.z / esc.z, -n.y / esc.y)).normalized()
            kp = tuple(round(c, 5) for c in p)
            kn = tuple(round(c, 3) for c in q)
            kt = tuple(round(c, 5) for c in tc[j]) if tc else None
            idx.append((vv.setdefault(kp, len(vv) + 1), nn.setdefault(kn, len(nn) + 1),
                        tcs.setdefault(kt, len(tcs) + 1) if kt else 0))
        faces.append((mid, idx))
    with open(os.path.join(SAIDA, nome + ".mtl"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# gerado por modelos/converter.py (cores de tela)\n")
        for h, mid in mats.items():
            f.write("newmtl c%s\nKd %s\n" % (h, " ".join("%.4f" % (int(h[i:i + 2], 16) / 255) for i in (0, 2, 4))))
            if quer_uv:
                f.write("map_Kd ../textures/%s\n" % e["textura"])
            f.write("\n")
    with open(os.path.join(SAIDA, nome + ".obj"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# gerado por modelos/converter.py a partir de %s\nmtllib %s.mtl\no %s\n" % (e["arq"], nome, nome))
        for p in vv:
            f.write("v %.5f %.5f %.5f\n" % p)
        for q in nn:
            f.write("vn %.3f %.3f %.3f\n" % q)
        for q in tcs:
            f.write("vt %.5f %.5f\n" % q)
        atual = None
        nomes = {mid: h for h, mid in mats.items()}
        for mid, idx in sorted(faces, key=lambda t: t[0]):
            if mid != atual:
                f.write("usemtl c%s\n" % nomes[mid])
                atual = mid
            f.write("f %s\n" % " ".join(("%d/%d/%d" % (i[0], i[2], i[1])) if quer_uv else ("%d//%d" % (i[0], i[1])) for i in idx))
    print("%-9s tris=%-5d cores=%-3d final=%.2f x %.2f x %.2f  <- %s" %
          (nome, len(triangulos), len(mats), dim.x * esc.x, dim.z * esc.z, dim.y * esc.y, e["arq"]))


if __name__ == "__main__":
    so = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    for e in ENTRADAS:
        if not so or e["nome"] in so:
            converter(e)
