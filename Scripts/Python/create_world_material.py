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
    # Der Ausgangsname muss leer sein ("RGB" liefert False und laesst die Grundfarbe unverbunden - das Material
    # blieb dadurch leer und das Gelaende weiss). Rueckgabewert pruefen, sonst faellt es wieder niemandem auf.
    def connect(node, output, prop, label):
        if not unreal.MaterialEditingLibrary.connect_material_property(node, output, prop):
            raise RuntimeError("Verbindung fehlgeschlagen: " + label)

    connect(vertex_color, "", unreal.MaterialProperty.MP_BASE_COLOR, "Eckpunktfarbe -> Grundfarbe")
    connect(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS, "Rauheit")
    connect(specular, "", unreal.MaterialProperty.MP_SPECULAR, "Glanz")
    unreal.MaterialEditingLibrary.recompile_material(material)
    if not eal.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Material konnte nicht gespeichert werden")
    # Nachpruefen: nach dem Speichern muss die Grundfarbe wirklich an der Eckpunktfarbe haengen
    reloaded = eal.load_asset(full)
    if unreal.MaterialEditingLibrary.get_material_property_input_node(reloaded, unreal.MaterialProperty.MP_BASE_COLOR) is None:
        raise RuntimeError("Grundfarbe ist nach dem Speichern nicht verbunden")
    log("Gelaendematerial angelegt und geprueft: " + full)


main()
