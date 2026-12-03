"""K8-1 (Sichttest 2026-12-02): nur die beiden Explosionstoene neu einlesen, ohne die uebrigen Platzhalter und den
Tonkatalog anzufassen. Tonklasse und Raumklang des vorhandenen Assets bleiben erhalten (geprueft und ausgegeben).

Vorher: python -I Scripts/generate_sounds.py
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/reimport_explosion_sounds.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
SOURCE = "D:/MilSimClaude/Data/Audio/Placeholder"
DEST = "/Game/MilSim/Audio/Placeholder"

for name in ("SW_Explosion_Small", "SW_Explosion_Large"):
    path = "{}/{}".format(DEST, name)
    before = eal.load_asset(path)
    sound_class = before.get_editor_property("sound_class_object") if before else None
    attenuation = before.get_editor_property("attenuation_settings") if before else None
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", "{}/{}.wav".format(SOURCE, name))
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])
    wave = eal.load_asset(path)
    # Einstellungen des alten Assets wiederherstellen, falls der Import sie zurueckgesetzt hat
    if wave and sound_class and wave.get_editor_property("sound_class_object") != sound_class:
        wave.set_editor_property("sound_class_object", sound_class)
    if wave and attenuation and wave.get_editor_property("attenuation_settings") != attenuation:
        wave.set_editor_property("attenuation_settings", attenuation)
    if wave:
        eal.save_loaded_asset(wave, only_if_is_dirty=False)
    unreal.log("K8-1 neu eingelesen: {} Dauer {:.2f} s, Klasse {}, Raumklang {}".format(
        name, wave.get_editor_property("duration") if wave else -1,
        wave.get_editor_property("sound_class_object").get_name() if wave and wave.get_editor_property("sound_class_object") else "-",
        wave.get_editor_property("attenuation_settings").get_name() if wave and wave.get_editor_property("attenuation_settings") else "-"))
