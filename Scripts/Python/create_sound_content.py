"""Block TO (TO-M2): Platzhaltertoene einlesen und den Tonkatalog DA_SoundCatalog anlegen.

Vorher: python -I Scripts/generate_sounds.py (WAV nach Data/Audio/Placeholder).
- Toene nach /Game/MilSim/Audio/Placeholder, Schleifen (*_Loop) mit Wiederholung
- SA_MilSpatial: raeumliche Wiedergabe ohne eigene Abstandsdaempfung (die rechnet MilSim::Sound)
- DA_SoundCatalog: Ton, Klasse und Staerke je Waffenklasse (PLATZHALTER-Werte), Einschlag, Explosionen, Abschuss, Bett
- TO-M3: Tonklassen SC_MilCombat/SC_MilVehicles/SC_MilUI, Mischung SM_MilVolumes (Lautstaerken aus den Einstellungen,
  UMilAudioSubsystem), jede Welle ihrer Klasse zugeordnet; Oberflaechenklick im Katalog
- TO-M4: Motorschleifen je Art (Rad, Kette, Rotor, Strahl)
Eintrag in Config/DefaultGame.ini: SoundCatalog=/Game/MilSim/Audio/DA_SoundCatalog.DA_SoundCatalog

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/create_sound_content.py" -unattended -nopause -nosplash
"""

import os
import unreal

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
PROJECT = "D:/MilSimClaude"
SOURCE = PROJECT + "/Data/Audio/Placeholder"
DEST = "/Game/MilSim/Audio/Placeholder"
FOLDER = "/Game/MilSim/Audio"

# Waffenklasse: (Tonklasse, Staerke, Ton, Tonhoehe)
WEAPONS = {
    "Rifle": ("SMALL_ARMS", 0.5, "SW_Shot_Rifle", 1.0),
    "Sniper": ("SMALL_ARMS", 0.6, "SW_Shot_Rifle", 0.9),
    "Shotgun": ("SMALL_ARMS", 0.5, "SW_Shot_Rifle", 0.9),
    "MachineGun": ("SMALL_ARMS", 0.6, "SW_Shot_MG", 1.0),
    "GrenadeLauncher": ("SMALL_ARMS", 0.4, "SW_Shot_Rifle", 0.75),
    "Flare": ("SMALL_ARMS", 0.3, "SW_Shot_Rifle", 0.7),
    "Signal": ("SMALL_ARMS", 0.3, "SW_Shot_Rifle", 0.7),
    "HeavyMachineGun": ("HEAVY_WEAPONS", 0.8, "SW_Shot_MG", 0.85),
    "GrenadeMachineGun": ("HEAVY_WEAPONS", 0.7, "SW_Shot_Autocannon", 1.1),
    "CounterUAVGun": ("HEAVY_WEAPONS", 0.7, "SW_Shot_MG", 0.9),
    "Autocannon": ("HEAVY_WEAPONS", 0.9, "SW_Shot_Autocannon", 1.0),
    "AAGun": ("HEAVY_WEAPONS", 0.9, "SW_Shot_Autocannon", 1.05),
    "Cannon": ("HEAVY_WEAPONS", 1.2, "SW_Shot_Heavy", 1.0),
    "NavalGun": ("HEAVY_WEAPONS", 1.5, "SW_Shot_Heavy", 0.9),
    "AntiTank": ("HEAVY_WEAPONS", 0.9, "SW_Launch", 1.6),
    "ATGM": ("HEAVY_WEAPONS", 0.8, "SW_Launch", 1.8),
    "Manpads": ("HEAVY_WEAPONS", 0.8, "SW_Launch", 1.8),
    "SAM": ("HEAVY_WEAPONS", 1.0, "SW_Launch", 1.5),
    "AntiShip": ("HEAVY_WEAPONS", 1.2, "SW_Launch", 1.2),
    "Torpedo": ("HEAVY_WEAPONS", 0.6, "SW_Launch", 0.7),
    "Mortar": ("HEAVY_WEAPONS", 0.9, "SW_Launch", 1.4),
    "Artillery": ("HEAVY_WEAPONS", 1.5, "SW_Launch", 1.0),
    "Howitzer": ("HEAVY_WEAPONS", 1.5, "SW_Launch", 1.0),
    "RocketArtillery": ("HEAVY_WEAPONS", 1.3, "SW_Launch", 1.2),
}


def log(msg):
    unreal.log("[MilSim Ton] " + msg)


def set_any(obj, names, value):
    """Eigenschaft unter einem der moeglichen Python-Namen setzen (bool-Felder: mit bzw. ohne b_)."""
    for name in names:
        try:
            obj.set_editor_property(name, value)
            return name
        except Exception:
            continue
    raise RuntimeError("Eigenschaft nicht gefunden: " + ", ".join(names))


def import_wave(name):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", "{}/{}.wav".format(SOURCE, name))
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])
    wave = eal.load_asset("{}/{}".format(DEST, name))
    if wave and name.endswith("_Loop"):
        set_any(wave, ["looping", "b_looping"], True)
        eal.save_loaded_asset(wave, only_if_is_dirty=False)
    return wave


# TO-M3: Klasse je Ton (Lautstaerkeregler im Menue)
VEHICLE_WAVES = ("SW_Engine_", "SW_Rotor_", "SW_Jet_", "SW_Drone_")


def class_of(name):
    if name.startswith("SW_UI_"):
        return "SC_MilUI"
    if name.startswith(VEHICLE_WAVES):
        return "SC_MilVehicles"
    return "SC_MilCombat"


def ensure(name, cls, factory):
    path = FOLDER + "/" + name
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    return tools.create_asset(name, FOLDER, cls, factory)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    return tag


def main():
    waves = {}
    for file in sorted(os.listdir(SOURCE)):
        if file.endswith(".wav"):
            name = file[:-4]
            waves[name] = import_wave(name)
            log("Ton " + name)
    # Tonklassen und Mischung (TO-M3)
    classes = {n: ensure(n, unreal.SoundClass, unreal.SoundClassFactory()) for n in ("SC_MilCombat", "SC_MilVehicles", "SC_MilUI")}
    for c in classes.values():
        eal.save_loaded_asset(c, only_if_is_dirty=False)
    mix = ensure("SM_MilVolumes", unreal.SoundMix, unreal.SoundMixFactory())
    eal.save_loaded_asset(mix, only_if_is_dirty=False)
    for name, wave in waves.items():
        if wave:
            wave.set_editor_property("sound_class_object", classes[class_of(name)])
            eal.save_loaded_asset(wave, only_if_is_dirty=False)
    log("Tonklassen zugeordnet: {}".format(len(waves)))
    # raeumlich, ohne eigene Abstandsdaempfung
    path = FOLDER + "/SA_MilSpatial"
    att = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset("SA_MilSpatial", FOLDER, unreal.SoundAttenuation,
                                                                                   unreal.SoundAttenuationFactory())
    settings = att.get_editor_property("attenuation")
    set_any(settings, ["attenuate", "b_attenuate"], False)
    set_any(settings, ["spatialize", "b_spatialize"], True)
    att.set_editor_property("attenuation", settings)
    eal.save_loaded_asset(att, only_if_is_dirty=False)
    # Katalog
    path = FOLDER + "/DA_SoundCatalog"
    if eal.does_asset_exist(path):
        catalog = eal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.MilSoundCatalog)
        catalog = tools.create_asset("DA_SoundCatalog", FOLDER, unreal.MilSoundCatalog, factory)
    entries = []
    for cls, (sound_class, strength, wave, pitch) in WEAPONS.items():
        e = unreal.MilSoundWeapon()
        e.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + cls))
        e.set_editor_property("class_", getattr(unreal.MilSoundClass, sound_class)) if hasattr(e, "class_") else \
            set_any(e, ["class", "class_"], getattr(unreal.MilSoundClass, sound_class))
        e.set_editor_property("strength", strength)
        e.set_editor_property("shot", waves[wave])
        e.set_editor_property("pitch", pitch)
        entries.append(e)
    catalog.set_editor_property("weapons", entries)
    default = unreal.MilSoundWeapon()
    default.set_editor_property("strength", 0.5)
    default.set_editor_property("shot", waves["SW_Shot_Rifle"])
    catalog.set_editor_property("default_weapon", default)
    catalog.set_editor_property("impact", waves["SW_Impact"])
    catalog.set_editor_property("explosion_small", waves["SW_Explosion_Small"])
    catalog.set_editor_property("explosion_large", waves["SW_Explosion_Large"])
    catalog.set_editor_property("launch", waves["SW_Launch"])
    catalog.set_editor_property("bed_loop", waves["SW_Bed_Loop"])
    catalog.set_editor_property("ui_click", waves["SW_UI_Click"])
    # TO-M4: Motoren je EMilEngineKind (Wheeled, Tracked, Rotor, Jet) - Schleife und Staerke (PLATZHALTER)
    engines = []
    for wave, strength in (("SW_Engine_Wheeled_Loop", 0.7), ("SW_Engine_Tracked_Loop", 1.0), ("SW_Rotor_Loop", 1.2), ("SW_Jet_Loop", 1.5), ("SW_Drone_Loop", 0.5)):
        e = unreal.MilSoundEngine()
        e.set_editor_property("loop", waves[wave])
        e.set_editor_property("strength", strength)
        engines.append(e)
    catalog.set_editor_property("engines", engines)
    catalog.set_editor_property("spatial", att)
    eal.save_loaded_asset(catalog, only_if_is_dirty=False)
    log("DA_SoundCatalog: {} Waffenklassen".format(len(entries)))


main()
