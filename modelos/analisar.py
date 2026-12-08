"""analisar.py - mede os .obj de uma pasta (candidatos a modelo do jogo) e renderiza uma folha de previa.

Rodar:
  blender -b --python modelos/analisar.py -- <pasta com .obj> <imagem de saida.png>

Para cada arquivo mostra: triangulos, grupos (objetos), materiais, e o tamanho (X largura, Y altura,
Z profundidade; 1.0 = uma celula do jogo). Serve para decidir se o modelo e leve o bastante, se vem
em grupos separados (corpo e pernas) e que escala aplicar. Procura .obj em subpastas tambem.
"""
import math
import os
import sys

import bpy
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
pasta, saida = args[0], args[1]
arquivos = []
for raiz, _, nomes in os.walk(pasta):
    arquivos += [os.path.join(raiz, n) for n in sorted(nomes) if n.lower().endswith((".obj", ".glb"))]
arquivos.sort()

bpy.ops.wm.read_factory_settings(use_empty=True)
passo, por_linha = 2.6, 6
print("%-34s %6s %6s %5s  %s" % ("arquivo", "tris", "grupos", "mats", "tamanho X (larg) x Y (alt) x Z (prof)"))
for i, caminho in enumerate(arquivos):
    antes = set(bpy.data.objects)
    try:
        if caminho.lower().endswith(".glb"):
            bpy.ops.import_scene.gltf(filepath=caminho)
        else:
            bpy.ops.wm.obj_import(filepath=caminho, forward_axis="NEGATIVE_Z", up_axis="Y")
    except Exception as e:                                  # arquivo quebrado: avisa e segue
        print("%-34s ERRO ao ler: %s" % (os.path.relpath(caminho, pasta), e))
        continue
    novos = [o for o in bpy.data.objects if o not in antes and o.type == "MESH"]
    if not novos:
        print("%-34s sem malha" % os.path.relpath(caminho, pasta))
        continue
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in novos)
    mats = set(m.name for o in novos for m in o.data.materials if m)
    cantos = [o.matrix_world @ Vector(c) for o in novos for c in o.bound_box]
    mn = Vector((min(c.x for c in cantos), min(c.y for c in cantos), min(c.z for c in cantos)))
    mx = Vector((max(c.x for c in cantos), max(c.y for c in cantos), max(c.z for c in cantos)))
    dx, dy, dz = mx.x - mn.x, mx.z - mn.z, mx.y - mn.y      # Blender: Z para cima; o jogo: Y para cima
    print("%-34s %6d %6d %5d  %.2f x %.2f x %.2f" %
          (os.path.basename(caminho), tris, len(novos), len(mats), dx, dy, dz))
    # normaliza so para a folha de previa: base no chao, centrado, altura 1.6
    esc = 1.6 / max(dy, 0.001)
    cx, cy = (mn.x + mx.x) / 2, (mn.y + mx.y) / 2
    col, lin = i % por_linha, i // por_linha
    for o in novos:
        o.scale = (esc, esc, esc)
        o.location = ((o.location.x - cx) * esc + col * passo, (o.location.y - cy) * esc - lin * passo,
                      (o.location.z - mn.z) * esc)

for mat in bpy.data.materials:
    if mat.node_tree:
        no = mat.node_tree.nodes.get("Principled BSDF")
        if no:
            mat.diffuse_color = no.inputs["Base Color"].default_value

cena = bpy.context.scene
cena.render.engine = "BLENDER_WORKBENCH"
cena.display.shading.light = "STUDIO"
cena.display.shading.color_type = "MATERIAL"
cena.display.shading.show_cavity = False
cena.render.resolution_x = 1800
linhas = max(1, (len(arquivos) - 1) // por_linha + 1)
cena.render.resolution_y = max(500, 380 * linhas)
cena.world = bpy.data.worlds.new("fundo")
cena.world.color = (0.30, 0.30, 0.34)
cx = (min(por_linha, len(arquivos)) - 1) * passo / 2
cy = -(linhas - 1) * passo / 2
alvo = bpy.data.objects.new("alvo", None)
cena.collection.objects.link(alvo)
alvo.location = (cx, cy, 0.7)
cd = bpy.data.cameras.new("cam")
cd.type = "ORTHO"
cd.ortho_scale = por_linha * passo * 1.02
cam = bpy.data.objects.new("cam", cd)
cena.collection.objects.link(cam)
ang = math.radians(35)
cam.location = Vector((cx, cy - 14 * math.cos(ang), 14 * math.sin(ang) + 0.7))
t = cam.constraints.new("TRACK_TO")
t.target, t.track_axis, t.up_axis = alvo, "TRACK_NEGATIVE_Z", "UP_Y"
cena.camera = cam
cena.render.filepath = saida
bpy.ops.render.render(write_still=True)
print("folha:", saida)
