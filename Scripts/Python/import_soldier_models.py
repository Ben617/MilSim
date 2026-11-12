"""Kapitel FM (FM-6 Vorstufe): Soldatenfiguren je Haltung einlesen und in die Darstellungssaetze eintragen.

Vorher: Scripts/Blender/build_soldiers.py (FBX nach Data/Art/Soldiers/Source) und create_visual_content.py (Saetze
DA_Visual_Soldier, DA_Visual_SoldierKneel, DA_Visual_SoldierProne). Danach zeichnen Actor und Instanzen Figuren
statt Zylinder bzw. Teilekoerper (Einstellung bUseSoldierFigures).

M_MilSoldier: Grundfarbe aus den Eckpunktfarben; wo der Alphakanal 1 ist (Armbinde), die Fraktionsfarbe aus dem
Parameter "Color" (den setzen Actor und Instanzgruppen wie beim Platzhalter). Naesse aus MPC_MilScene.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/import_soldier_models.py" -unattended -nopause -nosplash
"""

import os

import unreal

SOURCE = "D:/MilSimClaude/Data/Art/Soldiers/Source"
DEST = "/Game/MilSim/Art/Soldiers"
MATERIALS = "/Game/MilSim/Materials"
VISUALS = "/Game/MilSim/Data/Visuals"
FIGURES = [("SM_Soldier_Stand", "DA_Visual_Soldier"), ("SM_Soldier_Kneel", "DA_Visual_SoldierKneel"),
           ("SM_Soldier_Prone", "DA_Visual_SoldierProne")]

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim Soldaten] " + msg)


def ensure_material():
    name = "M_MilSoldier"
    full = MATERIALS + "/" + name
    if eal.does_asset_exist(full):
        m = eal.load_asset(full)
        if not m.get_editor_property("used_with_nanite"):
            m.set_editor_property("used_with_nanite", True)
            mel.recompile_material(m)
            eal.save_loaded_asset(m, only_if_is_dirty=False)
        return m     # weiterverwenden (Loeschen scheitert, solange Figuren darauf verweisen)
    m = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    vc = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -900, 0)
    color = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 200)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    band = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -600, 0)
    mel.connect_material_expressions(vc, "", band, "A")
    mel.connect_material_expressions(color, "", band, "B")
    mel.connect_material_expressions(vc, "A", band, "Alpha")
    wet = mel.create_material_expression(m, unreal.MaterialExpressionCollectionParameter, -900, 350)
    wet.set_editor_property("collection", eal.load_asset(MATERIALS + "/MPC_MilScene"))
    wet.set_editor_property("parameter_name", "Wetness")
    dark = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -600, 300)
    dark.set_editor_property("const_a", 1.0)
    dark.set_editor_property("const_b", 0.75)
    mel.connect_material_expressions(wet, "", dark, "Alpha")
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 0)
    mel.connect_material_expressions(band, "", mul, "A")
    mel.connect_material_expressions(dark, "", mul, "B")
    rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -350, 250)
    rough.set_editor_property("r", 0.8)
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("used_with_nanite", True)   # sonst nimmt Nanite das Standardmaterial
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    log("Material " + full)
    return m


def import_mesh(name):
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
    for mesh_name, set_name in FIGURES:
        if not os.path.exists("{}/{}.fbx".format(SOURCE, mesh_name)):
            log("fehlt: " + mesh_name)
            continue
        mesh = import_mesh(mesh_name)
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
    log("{} von {} Figuren eingetragen".format(done, len(FIGURES)))


main()
