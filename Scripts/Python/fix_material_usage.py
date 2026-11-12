"""Nanite- und Instanz-Freigabe der eigenen Werkstoffe setzen und speichern (idempotent).

Ohne bUsedWithNanite nimmt die Engine fuer Nanite-Meshes das Standardmaterial ("missing bUsedWithNanite=True!
Default Material will be used in game") - gefunden 2026-11-12 an M_MilSoldier.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/fix_material_usage.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
NAMES = ["M_MilVehicle", "M_MilOptic", "M_MilFoliage", "M_MilProp", "M_MilSoldier"]

for name in NAMES:
    path = "/Game/MilSim/Materials/" + name
    if not eal.does_asset_exist(path):
        unreal.log("[MilSim Werkstoffe] fehlt: " + name)
        continue
    m = eal.load_asset(path)
    changed = []
    for prop in ("used_with_nanite", "used_with_instanced_static_meshes"):
        if not m.get_editor_property(prop):
            m.set_editor_property(prop, True)
            changed.append(prop)
    if changed:
        mel.recompile_material(m)
        eal.save_loaded_asset(m, only_if_is_dirty=False)
    unreal.log("[MilSim Werkstoffe] {}: {}".format(name, ", ".join(changed) if changed else "bereits gesetzt"))
