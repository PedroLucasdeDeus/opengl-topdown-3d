"""previa.py - renderiza uma imagem com os .obj de assets/models (confere o que o jogo vai ler).

Rodar:
  blender -b --python modelos/previa.py -- saida.png [nome1 nome2 ...]
Sem nomes, usa todos os .obj da pasta. Os modelos ficam em fileira, vistos de cima e de frente,
com a camera inclinada como a do jogo.
"""
import math
import os
import sys

import bpy
from mathutils import Vector

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PASTA = os.path.join(RAIZ, "assets", "models")

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
saida = args[0] if args else os.path.join(RAIZ, "previa.png")
nomes = args[1:] or sorted(f[:-4] for f in os.listdir(PASTA) if f.endswith(".obj"))

bpy.ops.wm.read_factory_settings(use_empty=True)
por_linha = 5
passo = 1.6
for i, nome in enumerate(nomes):
    antes = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=os.path.join(PASTA, nome + ".obj"), forward_axis="NEGATIVE_Z", up_axis="Y")
    novos = [o for o in bpy.data.objects if o not in antes]
    col, lin = i % por_linha, i // por_linha
    for o in novos:                               # o importador devolve Z para cima
        o.location.x += col * passo
        o.location.y -= lin * passo

for mat in bpy.data.materials:                   # cor da malha para o modo solido
    if mat.node_tree:
        no = mat.node_tree.nodes.get("Principled BSDF")
        if no:
            mat.diffuse_color = no.inputs["Base Color"].default_value

cena = bpy.context.scene
cena.render.engine = "BLENDER_WORKBENCH"
cena.display.shading.light = "STUDIO"
cena.display.shading.color_type = "MATERIAL"
cena.display.shading.show_shadows = False
cena.display.shading.show_cavity = False
cena.render.resolution_x = 1700
cena.render.resolution_y = 1000
cena.render.film_transparent = False
cena.world = bpy.data.worlds.new("fundo")
cena.world.color = (0.05, 0.04, 0.09)

linhas = (len(nomes) - 1) // por_linha + 1
cx = (min(por_linha, len(nomes)) - 1) * passo / 2
cy = -(linhas - 1) * passo / 2
alvo = bpy.data.objects.new("alvo", None)
cena.collection.objects.link(alvo)
alvo.location = (cx, cy, 0.5)
cam_d = bpy.data.cameras.new("cam")
cam_d.type = "ORTHO"
cam_d.ortho_scale = max(por_linha * passo, 3.0) * 1.05
cam = bpy.data.objects.new("cam", cam_d)
cena.collection.objects.link(cam)
ang = math.radians(float(os.environ.get("PREVIA_ANG", 63)))   # 63 = inclinacao da camera do jogo
cam.location = Vector((cx, cy - 12 * math.cos(ang), 12 * math.sin(ang) + 0.5))
trk = cam.constraints.new("TRACK_TO")
trk.target = alvo
trk.track_axis = "TRACK_NEGATIVE_Z"
trk.up_axis = "UP_Y"
cena.camera = cam

cena.render.filepath = saida
bpy.ops.render.render(write_still=True)
print("previa:", saida)
