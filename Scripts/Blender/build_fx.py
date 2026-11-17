"""Kapitel FX (docs/CONCEPT_EFFECTS.md): Grundformen des Effektsystems.

- SM_FxQuad: Flaeche 1 x 1 m in der YZ-Ebene, Vorderseite +X, Mitte im Ursprung; UV: U entlang Y, V entlang Z.
  Das Effektsystem dreht sie zur Kamera (weiche Flaeche) bzw. legt Y entlang der Flugrichtung (Streifen).
- SM_FxChunk: kantiges Truemmerstueck, etwa 1 m gross, Mitte im Ursprung (wird auf wenige Zentimeter skaliert).

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_fx.py
"""

import os
import random

import bmesh
import bpy
from mathutils import Vector

OUT = "D:/MilSimClaude/Data/Art/Fx/Source"


def export(ob):
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath="{}/{}.fbx".format(OUT, ob.name), use_selection=True, object_types={"MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", axis_forward="-Z", axis_up="Y",
                             mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False, path_mode="STRIP")
    print("[MilSim Fx] {}: {} Flaechen".format(ob.name, len(ob.data.polygons)))


def quad():
    me = bpy.data.meshes.new("SM_FxQuad")
    bm = bmesh.new()
    corners = [(0.0, -0.5, -0.5), (0.0, 0.5, -0.5), (0.0, 0.5, 0.5), (0.0, -0.5, 0.5)]
    verts = [bm.verts.new(c) for c in corners]
    face = bm.faces.new(verts)
    uv = bm.loops.layers.uv.new("UVMap")
    for loop in face.loops:
        co = loop.vert.co
        loop[uv].uv = (co.y + 0.5, co.z + 0.5)
    face.normal_update()
    if face.normal.x < 0:
        face.normal_flip()
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("SM_FxQuad", me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def chunk():
    rnd = random.Random(5)
    me = bpy.data.meshes.new("SM_FxChunk")
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.5)
    for v in bm.verts:
        v.co = v.co * rnd.uniform(0.6, 1.15)
        v.co.z *= 0.6
    bm.loops.layers.uv.new("UVMap")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("SM_FxChunk", me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    export(quad())
    bpy.ops.wm.read_factory_settings(use_empty=True)
    export(chunk())


main()
