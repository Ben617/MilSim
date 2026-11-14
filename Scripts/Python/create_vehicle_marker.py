"""Erkennungszeichen der Fahrzeuge (Spieltest 2026-11-14): Decal-Material M_MilFactionMarker.

Die flache Platte in Fraktionsfarbe schwebte bei den meisten Modellen ueber dem Aufbau. Ersatz: ein Decal, das von oben
auf das Heckdach projiziert wird und so auf der Oberflaeche des Modells liegt. Farbe ueber den Parameter "Color"
(Fraktionsfarbe, AMilVehicleRepresentationActor), Form: Quadrat mit dunklem Rand (PLATZHALTER fuer ein taktisches
Zeichen).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/create_vehicle_marker.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = "/Game/MilSim/Materials"
NAME = "M_MilFactionMarker"


def log(msg):
    unreal.log("[MilSim] " + msg)


def main():
    path = FOLDER + "/" + NAME
    if eal.does_asset_exist(path):
        m = eal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    color = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, -100)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.1, 0.2, 0.8, 1.0))
    # Rand: Abstand vom Mittelpunkt der Decal-Flaeche (UV) - innen Farbe, aussen ein dunkler Rand
    uv = mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 150)
    center = mel.create_material_expression(m, unreal.MaterialExpressionConstant2Vector, -900, 260)
    center.set_editor_property("r", 0.5)
    center.set_editor_property("g", 0.5)
    sub = mel.create_material_expression(m, unreal.MaterialExpressionSubtract, -700, 200)
    mel.connect_material_expressions(uv, "", sub, "A")
    mel.connect_material_expressions(center, "", sub, "B")
    absn = mel.create_material_expression(m, unreal.MaterialExpressionAbs, -560, 200)
    mel.connect_material_expressions(sub, "", absn, "")
    mask_r = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, -430, 160)
    mask_r.set_editor_property("r", True)
    mask_g = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, -430, 260)
    mask_g.set_editor_property("g", True)
    mel.connect_material_expressions(absn, "", mask_r, "")
    mel.connect_material_expressions(absn, "", mask_g, "")
    edge = mel.create_material_expression(m, unreal.MaterialExpressionMax, -300, 200)
    mel.connect_material_expressions(mask_r, "", edge, "A")
    mel.connect_material_expressions(mask_g, "", edge, "B")
    limit = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 320)
    limit.set_editor_property("r", 0.42)
    inner = mel.create_material_expression(m, unreal.MaterialExpressionIf, -150, 200)   # edge > 0.42: Rand
    mel.connect_material_expressions(edge, "", inner, "A")
    mel.connect_material_expressions(limit, "", inner, "B")
    dark = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 420)
    dark.set_editor_property("constant", unreal.LinearColor(0.02, 0.02, 0.02, 1.0))
    mel.connect_material_expressions(dark, "", inner, "A > B")
    mel.connect_material_expressions(color, "", inner, "A == B")
    mel.connect_material_expressions(color, "", inner, "A < B")
    mel.connect_material_property(inner, "", unreal.MaterialProperty.MP_BASE_COLOR)
    one = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 380)
    one.set_editor_property("r", 1.0)
    mel.connect_material_property(one, "", unreal.MaterialProperty.MP_OPACITY)
    rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 460)
    rough.set_editor_property("r", 0.8)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)
    log("Decal-Material " + path)


main()
