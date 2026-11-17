"""Kapitel AN (AN-M2): Soldat mit Skelett, Bewegungen und Einzelbildern einlesen, Bewegungskatalog DA_AnimCatalog anlegen.

Vorher: D:/Blender/blender.exe -b --factory-startup -P Scripts/Blender/build_soldier_rig.py
Ausserdem: import_soldier_models.py (statische Haltungsfiguren SM_Soldier_Stand/Kneel/Prone - stammen jetzt aus
derselben Figur); Reihenfolge und gemeinsamer Lauf sind egal.

MASSSTAB: build_soldier_rig.py gibt Figur und Bewegungen mit FBX_SCALE_ALL aus - die Zahlen stehen in Metern, die
Einheit in der Datei; hier wird convert_scene_unit=True gesetzt (Figur UND Bewegungen). Zusaetzlich gilt: Der Import
UEBER eine bestehende Figur wechselte bei jedem Lauf zwischen richtiger Groesse und 1/100 - unabhaengig von den
Optionen (2026-11-15 nachgewiesen: 190, 2, 190, 2 cm). Deshalb loescht das Skript SK_Soldier vor dem Einlesen, prueft
die Groesse und wiederholt notfalls. Die fruehere Vermutung (gespeicherte Benutzeroptionen) war falsch.

- SK_Soldier (Skeletal Mesh) + Skelett nach /Game/MilSim/Art/Soldiers/Anim
- AS_Soldier_<Name> (Anim Sequences) je FBX aus Data/Art/Soldiers/Anim
- SM_Soldier_<Loop>_<k> (statische Einzelbilder) nach /Game/MilSim/Art/Soldiers/Frames
- M_MilSoldier wird fuer Skeletal Meshes freigegeben
- DA_AnimCatalog: Figur, Bewegungen nach Namen, Einzelbilder je Schleife
- Pruefung: Hoehe, Laenge je Bewegung -> Log "[MilSim Anim]"; Knochen und Namen prueft der Test MilSim.Game.Anim.Catalog
Eintrag in Config/DefaultGame.ini: AnimCatalog=/Game/MilSim/Art/Soldiers/Anim/DA_AnimCatalog.DA_AnimCatalog

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/import_soldier_anims.py" -unattended -nopause -nosplash
"""

import os

import unreal

SOURCE = "D:/MilSimClaude/Data/Art/Soldiers/Source"
ANIMS = "D:/MilSimClaude/Data/Art/Soldiers/Anim"
DEST = "/Game/MilSim/Art/Soldiers/Anim"
FRAMES_DEST = "/Game/MilSim/Art/Soldiers/Frames"
MATERIAL = "/Game/MilSim/Materials/M_MilSoldier"
LOOPS = ["Walk", "Run", "KneelWalk", "Crawl"]
FRAMES = 8

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim Anim] " + msg)


def run(task):
    tools.import_asset_tasks([task])


def task_for(filename, dest, name, options):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    task.set_editor_property("factory", unreal.FbxFactory())
    return task


def unit_scale(data):
    """Einheit der Datei umrechnen (FBX_SCALE_ALL) - nicht den gespeicherten Benutzeroptionen ueberlassen."""
    data.set_editor_property("convert_scene", True)
    data.set_editor_property("convert_scene_unit", True)
    data.set_editor_property("import_uniform_scale", 1.0)


def import_skeletal():
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("create_physics_asset", False)
    data = options.get_editor_property("skeletal_mesh_import_data")
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property("import_morph_targets", False)
    unit_scale(data)
    run(task_for(SOURCE + "/SK_Soldier.fbx", DEST, "SK_Soldier", options))
    mesh = eal.load_asset(DEST + "/SK_Soldier")
    return mesh


def import_anim(path, name, skeleton):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", False)
    options.set_editor_property("import_animations", True)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("skeleton", skeleton)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    data = options.get_editor_property("anim_sequence_import_data")
    data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    data.set_editor_property("remove_redundant_keys", False)
    data.set_editor_property("import_bone_tracks", True)
    unit_scale(data)
    run(task_for(path, DEST, name, options))
    return eal.load_asset("{}/{}".format(DEST, name))


def import_static(name, material):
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
    run(task_for("{}/{}.fbx".format(SOURCE, name), FRAMES_DEST, name, options))
    mesh = eal.load_asset("{}/{}".format(FRAMES_DEST, name))
    if mesh:
        mesh.set_material(0, material)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    return mesh


def main():
    material = eal.load_asset(MATERIAL)
    if material is None:
        log("FEHLER: " + MATERIAL + " fehlt - zuerst import_soldier_models.py")
        return
    if not material.get_editor_property("used_with_skeletal_mesh"):
        material.set_editor_property("used_with_skeletal_mesh", True)
        mel.recompile_material(material)
        eal.save_loaded_asset(material, only_if_is_dirty=False)
        log("M_MilSoldier fuer Skeletal Meshes freigegeben")

    # Der Import UEBER die bestehende Figur wechselte bei jedem Lauf zwischen richtiger Groesse und 1/100 (der Massstab
    # wird offenbar relativ zum vorigen Stand angewendet). Deshalb: vorher loeschen, Groesse pruefen, notfalls einmal
    # wiederholen.
    mesh = None
    for attempt in range(3):
        if eal.does_asset_exist(DEST + "/SK_Soldier"):
            eal.delete_asset(DEST + "/SK_Soldier")
        mesh = import_skeletal()
        if mesh is None:
            log("FEHLER: SK_Soldier nicht eingelesen")
            return
        height = mesh.get_bounds().box_extent.z * 2.0
        if 150.0 < height < 220.0:
            break
        log("Figur {:.0f} cm hoch - Import wird wiederholt (Versuch {})".format(height, attempt + 1))
    skeleton = mesh.get_editor_property("skeleton")
    # das Skelett ist ein eigenes Paket - ohne Speichern verlieren die Bewegungen beim naechsten Start ihr Skelett
    eal.save_loaded_asset(skeleton, only_if_is_dirty=False)
    log("Skelett gespeichert: " + skeleton.get_path_name())
    # Materialplatz neu aufbauen (Aendern der zurueckgegebenen Kopien wirkt nicht)
    old = mesh.get_editor_property("materials")
    slot = old[0].get_editor_property("material_slot_name") if len(old) else "Soldier"
    mats = [unreal.SkeletalMaterial(material_interface=material, material_slot_name=slot)]
    mesh.set_editor_property("materials", mats)
    eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    check = mesh.get_editor_property("materials")[0].get_editor_property("material_interface")
    log("Material der Figur: {}".format(check.get_name() if check else "FEHLT"))
    bounds = mesh.get_bounds()
    log("SK_Soldier: Hoehe {:.0f} cm, {} Materialplaetze (Knochenzahl prueft MilSim.Game.Anim.Catalog)".format(
        bounds.box_extent.z * 2.0, len(mats)))
    if not 150.0 < bounds.box_extent.z * 2.0 < 220.0:
        log("FEHLER: Figur hat die falsche Groesse (Massstab des FBX-Imports) - Abbruch")
        return

    sequences = {}
    for file in sorted(os.listdir(ANIMS)):
        if not file.endswith(".fbx"):
            continue
        asset_name = file[:-4]
        anim = import_anim("{}/{}".format(ANIMS, file), asset_name, skeleton)
        if anim is None:
            log("FEHLER: " + asset_name)
            continue
        key = asset_name.replace("AS_Soldier_", "")
        sequences[key] = anim
        log("{}: {:.2f} s".format(key, anim.get_play_length()))

    frames = {}
    for loop in LOOPS:
        meshes = []
        for k in range(FRAMES):
            m = import_static("SM_Soldier_{}_{}".format(loop, k), material)
            if m is not None:
                meshes.append(m)
        frames[loop] = unreal.MilAnimFrames(frames=meshes)
        log("Einzelbilder {}: {}".format(loop, len(meshes)))

    path = DEST + "/DA_AnimCatalog"
    if eal.does_asset_exist(path):
        catalog = eal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.MilAnimCatalog)
        catalog = tools.create_asset("DA_AnimCatalog", DEST, unreal.MilAnimCatalog, factory)
    catalog.set_editor_property("mesh", mesh)
    catalog.set_editor_property("sequences", sequences)
    catalog.set_editor_property("frames", frames)
    eal.save_loaded_asset(catalog, only_if_is_dirty=False)
    log("DA_AnimCatalog: {} Bewegungen, {} Schleifen mit Einzelbildern".format(len(sequences), len(frames)))


main()
