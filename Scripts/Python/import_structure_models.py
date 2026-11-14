"""Kapitel FM: Modelle der Feldbefestigungen und Gelaendeobjekte einlesen und im Katalog DA_StructureModels eintragen.

Vorher: Scripts/Blender/build_structures.py (FBX nach Data/Art/Structures/Source, Masse aus structures.csv).
Danach zeigt AMilStructureActor fertige, unbeschaedigte Bauwerke als Modell (Schaden weiter ueber die Bauteile).

- M_MilProp: Grundfarbe aus den Eckpunktfarben (Erde, Sandsack, Beton, Holz, Stahl, Laub), Naesse aus MPC_MilScene
- je Bauwerk ein Static Mesh (Nanite an), Katalog: Definitionsname -> Modell (Feld Hull, Typ UMilVehicleModelCatalog)

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/import_structure_models.py" -unattended -nopause -nosplash
"""

import csv
import os

import unreal

PROJECT = "D:/MilSimClaude"
SOURCE = PROJECT + "/Data/Art/Structures/Source"
CSV = PROJECT + "/Data/Art/Structures/structures.csv"
DEST = "/Game/MilSim/Art/Structures"
CATALOG = DEST + "/DA_StructureModels"
MATERIALS = "/Game/MilSim/Materials"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim Bauwerke] " + msg)


def ensure_material(name):
    """Eckpunktfarben-Material (wie M_MilFoliage); ein vorhandenes wird weiterverwendet."""
    full = MATERIALS + "/" + name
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
    dark = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -500, 100)
    dark.set_editor_property("const_a", 1.0)
    dark.set_editor_property("const_b", 0.7)
    mel.connect_material_expressions(wet, "", dark, "Alpha")
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 0)
    mel.connect_material_expressions(vc, "", mul, "A")
    mel.connect_material_expressions(dark, "", mul, "B")
    rough = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -300, 250)
    rough.set_editor_property("const_a", 0.85)
    rough.set_editor_property("const_b", 0.4)
    mel.connect_material_expressions(wet, "", rough, "Alpha")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m.set_editor_property("used_with_nanite", True)   # sonst nimmt Nanite das Standardmaterial
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    log("Material " + full)
    return m


def import_mesh(name):
    # Ein vorhandenes Asset liest mit seinen gespeicherten Einstellungen neu ein; stand dort "Eckpunktfarben ignorieren",
    # kam ein Modell mit neuer Geometrie weiss an (FW-M3, Holzbunker). Darum vorher auf Ersetzen stellen.
    # Spieltest 2026-11-14: Das Umstellen genuegte nicht - beim Ersetzen blieb IGNORE stehen (eingebaute Kampfstaende weiss).
    # Ein so eingestelltes, erzeugtes Modell wird darum geloescht und neu angelegt (der Katalog wird unten neu gesetzt).
    existing = "{}/{}".format(DEST, name)
    if eal.does_asset_exist(existing):
        old = eal.load_asset(existing)
        data_old = old.get_editor_property("asset_import_data") if old else None
        # SM_Structure_TankTrap steht direkt in L_Land_Test - nicht loeschen (der Verweis ginge verloren)
        if isinstance(data_old, unreal.FbxStaticMeshImportData) and name != "SM_Structure_TankTrap" and                 data_old.get_editor_property("vertex_color_import_option") != unreal.VertexColorImportOption.REPLACE:
            log("Eckpunktfarben waren ausgeschaltet - neu angelegt: " + name)
            eal.delete_asset(existing)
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
    material = ensure_material("M_MilProp")
    models = {}
    rows = list(csv.DictReader(open(CSV, encoding="utf-8")))
    for row in rows:
        sid = row["id"]
        name = "SM_" + sid.replace("DA_", "")
        if not os.path.exists("{}/{}.fbx".format(SOURCE, name)):
            continue
        mesh = import_mesh(name)
        if mesh is None:
            log("Einlesen fehlgeschlagen: " + name)
            continue
        mesh.set_material(0, material)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
        entry = unreal.MilVehicleModel()
        entry.set_editor_property("hull", mesh)
        models[sid] = entry
    catalog = eal.load_asset(CATALOG) if eal.does_asset_exist(CATALOG) else None
    if catalog is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.MilVehicleModelCatalog)
        catalog = tools.create_asset("DA_StructureModels", DEST, unreal.MilVehicleModelCatalog, factory)
    # Nachschublager: Modell in den Darstellungssatz DA_Visual_Depot (kein Bauwerk, eigener Actor)
    if os.path.exists(SOURCE + "/SM_Depot.fbx"):
        depot = import_mesh("SM_Depot")
        visual = eal.load_asset("/Game/MilSim/Data/Visuals/DA_Visual_Depot")
        if depot and visual:
            depot.set_material(0, material)
            eal.save_loaded_asset(depot, only_if_is_dirty=False)
            visual.set_editor_property("meshes", [depot, depot])
            visual.set_editor_property("content_expected", True)
            eal.save_loaded_asset(visual, only_if_is_dirty=False)
            log("Nachschublager -> DA_Visual_Depot")
    catalog.set_editor_property("models", models)
    eal.save_loaded_asset(catalog, only_if_is_dirty=False)
    log("{} von {} Bauwerken eingetragen".format(len(models), len(rows)))


main()
