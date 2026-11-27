"""Kapitel ZG (ZG-M3/M4): Bodenspuren einlesen - Krater, Brandfleck, Ketten- und Reifenspur.

Vorher: Scripts/Blender/build_ground_marks.py (FBX nach Data/Art/Ground/Source).
Ziel: /Game/MilSim/Art/Ground/SM_*; Material M_MilFoliage (Eckpunktfarbe, matt, Naesse; aus import_vegetation_models.py).
Ohne Nanite (flache Instanzen in grosser Zahl), ohne Kollision (nur Bild).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/import_ground_marks.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import os

import unreal

SOURCE = "D:/MilSimClaude/Data/Art/Ground/Source"
DEST = "/Game/MilSim/Art/Ground"
MATERIAL = "/Game/MilSim/Materials/M_MilFoliage"
MARKS = ["SM_Crater", "SM_Scorch", "SM_TrackMark", "SM_TireMark"]

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim Bodenspuren] " + msg)


def import_mark(name):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("build_nanite", False)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", "{}/{}.fbx".format(SOURCE, name))
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    task.set_editor_property("factory", unreal.FbxFactory())
    tools.import_asset_tasks([task])
    return eal.load_asset("{}/{}".format(DEST, name))


def main():
    material = eal.load_asset(MATERIAL)
    if material is None:
        raise RuntimeError("M_MilFoliage fehlt (import_vegetation_models.py)")
    done = 0
    for name in MARKS:
        if not os.path.exists("{}/{}.fbx".format(SOURCE, name)):
            log("fehlt: " + name)
            continue
        mesh = import_mark(name)
        if mesh is None:
            log("Einlesen fehlgeschlagen: " + name)
            continue
        mesh.set_material(0, material)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
        done += 1
        log("{} ({} Dreiecke)".format(name, mesh.get_num_triangles(0)))
    log("{} von {} Bodenspuren eingelesen".format(done, len(MARKS)))


main()
