"""Kapitel NA (Rest): Nachbearbeitungs-Material fuer den Bildfilter Waermebild (Taste L).

M_PP_Thermal: Die Szene wird zu einem dunklen Graubild (kaltes Gelaende), alles mit Custom-Stencil > 0 leuchtet hell
nach seinem Stencil-Wert (Soldaten warm, Fahrzeuge nach ihrer Waermesignatur, siehe UMilSceneLookSubsystem).
Voraussetzung: r.CustomDepth=3 (Config/DefaultEngine.ini). PLATZHALTER-Look, nur Darstellung.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_thermal_view.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import unreal

MATERIALS = "/Game/MilSim/Materials"
NAME = "M_PP_Thermal"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

THERMAL_HLSL = """
float lum = dot(saturate(Scene.rgb), float3(0.3, 0.59, 0.11));
float cold = lum * 0.35 + 0.04;
float heat = saturate(Stencil / 255.0);
float v = heat > 0.0 ? lerp(0.6, 1.0, heat) : cold;
return float3(v, v, v);
"""


def log(msg):
    unreal.log("[MilSim Thermal] " + msg)


def main():
    path = MATERIALS + "/" + NAME
    if eal.does_asset_exist(path):
        m = eal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(NAME, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

    scene = mel.create_material_expression(m, unreal.MaterialExpressionSceneTexture, -600, 0)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    stencil = mel.create_material_expression(m, unreal.MaterialExpressionSceneTexture, -600, 200)
    stencil.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_CUSTOM_STENCIL)

    node = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -250, 80)
    node.set_editor_property("code", THERMAL_HLSL)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property("description", "Waermebild")
    inputs = []
    for pin in ("Scene", "Stencil"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", pin)
        inputs.append(ci)
    node.set_editor_property("inputs", inputs)

    if not mel.connect_material_expressions(scene, "Color", node, "Scene"):
        raise RuntimeError("Verbindung Scene fehlgeschlagen")
    # Custom-Stencil liegt im Rotkanal (0..255)
    mask = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, -420, 200)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", False)
    mask.set_editor_property("b", False)
    mask.set_editor_property("a", False)
    if not mel.connect_material_expressions(stencil, "Color", mask, ""):
        raise RuntimeError("Verbindung Stencil fehlgeschlagen")
    if not mel.connect_material_expressions(mask, "", node, "Stencil"):
        raise RuntimeError("Verbindung Maske fehlgeschlagen")
    if not mel.connect_material_property(node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Verbindung Ausgabe fehlgeschlagen")

    mel.recompile_material(m)
    if not eal.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError(NAME + " konnte nicht gespeichert werden")
    log("Material " + path)


main()
