"""Vegetation Stufe 2 (GR-M5 / Kapitel FM): Pflanzenmodelle einlesen und in die Darstellungssaetze eintragen.

Vorher: Scripts/Blender/build_vegetation.py (FBX nach Data/Art/Vegetation/Source) und create_visual_content.py
(Saetze DA_Visual_Tree, DA_Visual_TreeLeaf, DA_Visual_Bush). Danach streut die Vegetation die Modelle statt der
Platzhalter (UMilVegetationComponent nimmt ein echtes Modell im Satz vor der Teileliste).

- M_MilFoliage: Grundfarbe aus den Eckpunktfarben (Rinde, Nadeln, Laub), matt; Naesse dunkelt ab (MPC_MilScene).
- Je Pflanze ein Static Mesh (Nanite an, Eckpunktfarben ersetzen), Satz-Meshes = [Actor, Instanz] = dasselbe Modell.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/import_vegetation_models.py" -unattended -nopause -nosplash
"""

import os

import unreal

SOURCE = "D:/MilSimClaude/Data/Art/Vegetation/Source"
DEST = "/Game/MilSim/Art/Vegetation"
MATERIALS = "/Game/MilSim/Materials"
VISUALS = "/Game/MilSim/Data/Visuals"
PLANTS = [("SM_Tree_Conifer", "DA_Visual_Tree"), ("SM_Tree_Leaf", "DA_Visual_TreeLeaf"), ("SM_Bush", "DA_Visual_Bush"),
          ("SM_Grass", "DA_Visual_Grass"), ("SM_Reed", "DA_Visual_Reed"),	# LA-M4
          # ZG-M5/M6 (Scripts/Blender/build_crops.py)
          ("SM_GrassTall", "DA_Visual_GrassTall"), ("SM_Flowers", "DA_Visual_Flowers"), ("SM_Wheat", "DA_Visual_Wheat"),
          ("SM_Maize", "DA_Visual_Maize"), ("SM_Rapeseed", "DA_Visual_Rapeseed"), ("SM_Sprout", "DA_Visual_Sprout"),
          ("SM_Stubble", "DA_Visual_Stubble")]

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim Vegetation] " + msg)


def ensure_material():
    name = "M_MilFoliage"
    full = MATERIALS + "/" + name
    # Vorhandenes Material weiterverwenden (Loeschen scheitert, solange Pflanzen darauf verweisen)
    if eal.does_asset_exist(full):
        m = eal.load_asset(full)
        if not m.get_editor_property("used_with_nanite"):
            m.set_editor_property("used_with_nanite", True)
            mel.recompile_material(m)
            eal.save_loaded_asset(m, only_if_is_dirty=False)
        return m
    m = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    vc = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -800, 0)
    wet = mel.create_material_expression(m, unreal.MaterialExpressionCollectionParameter, -800, 200)
    wet.set_editor_property("collection", eal.load_asset(MATERIALS + "/MPC_MilScene"))
    wet.set_editor_property("parameter_name", "Wetness")
    # Naesse: bis 30 % dunkler, glaenzender
    dark = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -500, 100)
    dark.set_editor_property("const_a", 1.0)
    dark.set_editor_property("const_b", 0.7)
    mel.connect_material_expressions(wet, "", dark, "Alpha")
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 0)
    mel.connect_material_expressions(vc, "", mul, "A")
    mel.connect_material_expressions(dark, "", mul, "B")
    rough = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -300, 250)
    rough.set_editor_property("const_a", 0.85)
    rough.set_editor_property("const_b", 0.45)
    mel.connect_material_expressions(wet, "", rough, "Alpha")
    spec = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 400)
    spec.set_editor_property("r", 0.3)
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("used_with_nanite", True)   # sonst nimmt Nanite das Standardmaterial
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    log("Material " + full)
    return m


def import_plant(name):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("build_nanite", True)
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
    material = ensure_material()
    done = 0
    for mesh_name, set_name in PLANTS:
        if not os.path.exists("{}/{}.fbx".format(SOURCE, mesh_name)):
            log("fehlt: " + mesh_name)
            continue
        mesh = import_plant(mesh_name)
        visual = eal.load_asset("{}/{}".format(VISUALS, set_name))
        if mesh is None or visual is None:
            log("Einlesen oder Satz fehlgeschlagen: {} / {}".format(mesh_name, set_name))
            continue
        mesh.set_material(0, material)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
        visual.set_editor_property("meshes", [mesh, mesh])
        visual.set_editor_property("content_expected", True)
        eal.save_loaded_asset(visual, only_if_is_dirty=False)
        done += 1
        log("{} -> {} ({} Dreiecke)".format(mesh_name, set_name, mesh.get_num_triangles(0)))
    log("{} von {} Pflanzen eingetragen".format(done, len(PLANTS)))


main()
