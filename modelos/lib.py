"""lib.py - ferramentas para montar modelos low poly no Blender (rodar com blender -b --python).

Cada modelo e um conjunto de formas simples (caixas, cones) com cor chapada por peca.
Unidades: 1 unidade = 1 celula do jogo. A origem fica no centro da base (z = 0 e o chao).
No Blender o eixo Z e para cima e a FRENTE do modelo e -Y; ao exportar, o OBJ sai com Y para
cima e a frente em +Z (a que aponta para a camera do jogo).
"""
import math
import os
import bpy
import bmesh
from mathutils import Matrix

# Pasta de saida dos .obj, relativa a este arquivo.
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAIDA = os.path.join(RAIZ, "assets", "models")

_cores = {}     # nome do material -> (r, g, b)


def cor(nome, r, g, b):
    """Registra uma cor com nome (valores de 0 a 1) e devolve o nome."""
    _cores[nome] = (r, g, b)
    return nome


class Modelo:
    """Um modelo com um ou mais grupos (cada grupo vira um objeto 'o nome' no .obj)."""

    def __init__(self, nome):
        self.nome = nome
        self.grupos = {}        # nome do grupo -> bmesh
        self.materiais = []     # nomes de material, na ordem dos indices

    def _bm(self, grupo):
        if grupo not in self.grupos:
            self.grupos[grupo] = bmesh.new()
        return self.grupos[grupo]

    def _mat(self, nome):
        if nome not in self.materiais:
            self.materiais.append(nome)
        return self.materiais.index(nome)

    def _pintar(self, verts, mat):
        idx = self._mat(mat)
        faces = set(f for v in verts for f in v.link_faces)
        for f in faces:
            f.material_index = idx

    def caixa(self, cx, cy, z0, sx, sy, sz, mat, rz=0.0, grupo="corpo"):
        """Caixa de tamanho (sx, sy, sz) com o centro da base em (cx, cy, z0); rz em graus."""
        bm = self._bm(grupo)
        verts = bmesh.ops.create_cube(bm, size=1.0)["verts"]
        bmesh.ops.scale(bm, vec=(sx, sy, sz), verts=verts)
        if rz:
            bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(rz), 3, "Z"), verts=verts)
        bmesh.ops.translate(bm, vec=(cx, cy, z0 + sz / 2), verts=verts)
        self._pintar(verts, mat)

    def cone(self, cx, cy, z0, r1, r2, altura, mat, lados=6, grupo="corpo"):
        """Tronco de cone com poucos lados (r1 na base, r2 no topo; r2 = 0 vira piramide)."""
        bm = self._bm(grupo)
        verts = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=lados,
                                      radius1=r1, radius2=r2, depth=altura)["verts"]
        bmesh.ops.translate(bm, vec=(cx, cy, z0 + altura / 2), verts=verts)
        self._pintar(verts, mat)

    def exportar(self, arquivo=None):
        """Escreve assets/models/<nome>.obj (+ .mtl) e devolve o caminho."""
        arquivo = arquivo or (self.nome + ".obj")
        os.makedirs(SAIDA, exist_ok=True)
        # cena vazia so com este modelo
        bpy.ops.wm.read_factory_settings(use_empty=True)
        mats = []
        for nome in self.materiais:
            m = bpy.data.materials.new(nome)
            r, g, b = _cores[nome]
            m.diffuse_color = (r, g, b, 1.0)
            if m.node_tree is None:
                m.use_nodes = True
            no = m.node_tree.nodes.get("Principled BSDF")
            if no:
                no.inputs["Base Color"].default_value = (r, g, b, 1.0)
            mats.append(m)
        for gnome, bm in self.grupos.items():
            malha = bpy.data.meshes.new(gnome)
            bm.to_mesh(malha)
            for m in mats:
                malha.materials.append(m)
            obj = bpy.data.objects.new(gnome, malha)
            bpy.context.scene.collection.objects.link(obj)
            obj.select_set(True)
        caminho = os.path.join(SAIDA, arquivo)
        bpy.ops.wm.obj_export(filepath=caminho, export_selected_objects=True,
                              forward_axis="NEGATIVE_Z", up_axis="Y",
                              export_materials=True, export_normals=True, export_uv=False,
                              export_triangulated_mesh=True)
        return caminho
