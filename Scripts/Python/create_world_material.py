"""Kapitel W: Platzhalter-Material fuer das Gelaende (M_MilTerrain).

Das Gelaendenetz faerbt seine Eckpunkte nach dem Untergrund der Flaechenkarte (Wald dunkelgruen, offenes Gelaende
hellgruen, Wasser blau, Schlamm braun, Schnee weiss, Strasse grau). Dieses Material zeigt diese Farbe an:
Eckpunktfarbe -> Grundfarbe, matt, ohne Glanz. PLATZHALTER - keine Texturen.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_world_material.py" -unattended -nopause -nosplash
"""

import unreal

PACKAGE_PATH = "/Game/MilSim/Materials"
NAME = "M_MilTerrain"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def main():
    full = "{}/{}".format(PACKAGE_PATH, NAME)
    if eal.does_asset_exist(full):
        log("Material existiert bereits, wird neu angelegt: " + full)
        eal.delete_asset(full)
    factory = unreal.MaterialFactoryNew()
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PACKAGE_PATH, unreal.Material, factory)
    if material is None:
        raise RuntimeError("Material konnte nicht angelegt werden")

    vertex_color = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionVertexColor, -400, 0)
    roughness = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 220)
    roughness.set_editor_property("r", 0.92)
    specular = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 340)
    specular.set_editor_property("r", 0.05)
    unreal.MaterialEditingLibrary.connect_material_property(vertex_color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    unreal.MaterialEditingLibrary.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)
    unreal.MaterialEditingLibrary.recompile_material(material)
    if not eal.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Material konnte nicht gespeichert werden")
    log("Gelaendematerial angelegt: " + full)


main()
