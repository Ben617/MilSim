"""Legt die Taktiken des Taktikkapitels an (idempotent, docs/CONCEPT_TACTICS.md).

Angriff, ueberschlagend angreifen, Ausweichen, ueberschlagend ausweichen, Verzoegern, Verteidigen, Beobachten (PLATZHALTER-Werte,
je Taktik im Asset anpassbar); KI-Standard (DA_OrgAI_Default) nutzt die Taktiken (T-M8).

Voraussetzung: create_phase1_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_tactics_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    if not name:
        return tag
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        log("Aktualisiere " + path)
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def transition(condition, next_phase, value=0.0):
    t = unreal.MilTacticTransition()
    t.set_editor_property("condition", getattr(unreal.MilTacticCondition, condition))
    t.set_editor_property("value", value)
    t.set_editor_property("next_phase", next_phase)
    return t


def phase(name, behavior, transitions, fast=False, roe="", close=False):
    p = unreal.MilTacticPhase()
    p.set_editor_property("display_name", unreal.Text(name))
    p.set_editor_property("behavior", getattr(unreal.MilTacticBehavior, behavior))
    p.set_editor_property("fast", fast)
    p.set_editor_property("roe", make_tag(roe))
    p.set_editor_property("transitions", transitions)
    p.set_editor_property("close_assault", close)  # Einbruch mit Handgranaten/Nahkampf (N-M7)
    return p


FIRE = "MilSim.ROE.FireAtWill"

# (Asset, Tag, Anzeigename, Phasen)
TACTICS = [
    ("DA_Tactic_Attack", "MilSim.Tactic.Attack", "Angriff", lambda: [
        phase("Annäherung", "MOVE", [transition("ENEMY_CLOSER_THAN", 1, 30000.0), transition("PHASE_COMPLETE", 3)], roe=FIRE),
        phase("Feuer und Bewegung", "BOUND", [transition("ENEMY_CLOSER_THAN", 2, 2500.0), transition("PHASE_COMPLETE", 2)], fast=True, roe=FIRE),  # Einbruch ab 25 m (N-M7)
        phase("Einbruch", "MOVE", [transition("PHASE_COMPLETE", 3)], fast=True, roe=FIRE, close=True),
        phase("Ziel sichern", "DEFEND", [transition("PHASE_COMPLETE", -1)]),
    ]),
    ("DA_Tactic_BoundingAttack", "MilSim.Tactic.BoundingAttack", "Überschlagend angreifen", lambda: [
        phase("Überschlagend vorgehen", "BOUND", [transition("PHASE_COMPLETE", 1)], fast=True, roe=FIRE),
        phase("Ziel sichern", "DEFEND", [transition("PHASE_COMPLETE", -1)]),
    ]),
    ("DA_Tactic_Withdraw", "MilSim.Tactic.Withdraw", "Ausweichen", lambda: [
        phase("Absetzen", "MOVE", [transition("PHASE_COMPLETE", 1)], fast=True, roe=FIRE),
        phase("Ausweichstellung beziehen", "DEFEND", [transition("PHASE_COMPLETE", -1)]),
    ]),
    ("DA_Tactic_BoundingWithdraw", "MilSim.Tactic.BoundingWithdraw", "Überschlagend ausweichen", lambda: [
        phase("Überschlagend absetzen", "BOUND", [transition("PHASE_COMPLETE", 1)], fast=True, roe=FIRE),
        phase("Ausweichstellung beziehen", "DEFEND", [transition("PHASE_COMPLETE", -1)]),
    ]),
    ("DA_Tactic_Delay", "MilSim.Tactic.Delay", "Verzögern", lambda: [
        phase("Verzögern", "DELAY", [transition("PHASE_COMPLETE", -1)]),
    ]),
    ("DA_Tactic_Defend", "MilSim.Tactic.Defend", "Verteidigen", lambda: [
        phase("Verteidigen", "DEFEND", []),
    ]),
    ("DA_Tactic_Observe", "MilSim.Tactic.Observe", "Beobachten", lambda: [
        phase("Beobachtungsstelle beziehen", "MOVE", [transition("PHASE_COMPLETE", 1)], roe="MilSim.ROE.HoldFire"),
        phase("Beobachten", "OBSERVE", []),
    ]),
]


def main():
    for name, tag, display, phases in TACTICS:
        asset = get_or_create(DATA_ROOT + "/Tactics", name, unreal.MilTacticDefinition)
        asset.set_editor_property("tactic_tag", make_tag(tag))
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("phases", phases())
        asset.set_editor_property("bound_distance", 4000.0)
        asset.set_editor_property("overwatch_range", 40000.0)
        asset.set_editor_property("sector_spacing", 3000.0)
        asset.set_editor_property("cover_search_radius", 2500.0)
        asset.set_editor_property("open_fire_distance", 25000.0)
        asset.set_editor_property("position_spacing", 15000.0)
        asset.set_editor_property("delay_trigger_distance", 20000.0)
        asset.set_editor_property("delay_loss_fraction", 0.25)
        asset.set_editor_property("observe_range", 60000.0)
        save(asset)
    # KI nutzt die Taktiken (T-M8)
    ai = eal.load_asset(DATA_ROOT + "/AI/DA_OrgAI_Default")
    if ai is None:
        raise RuntimeError("DA_OrgAI_Default fehlt (zuerst create_phase1_content.py)")
    params = ai.get_editor_property("params")
    params.set_editor_property("use_tactics", True)
    params.set_editor_property("attack_tactic", make_tag("MilSim.Tactic.BoundingAttack"))
    params.set_editor_property("withdraw_tactic", make_tag("MilSim.Tactic.BoundingWithdraw"))
    params.set_editor_property("defend_tactic", make_tag("MilSim.Tactic.Defend"))
    # KA-M7: Verzoegern und Beobachten (vorher als manueller Editor-Schritt offen)
    params.set_editor_property("delay_tactic", make_tag("MilSim.Tactic.Delay"))
    params.set_editor_property("observe_tactic", make_tag("MilSim.Tactic.Observe"))
    params.set_editor_property("suppress_support_range", 25000.0)
    ai.set_editor_property("params", params)
    save(ai)
    log("Taktiken fertig (KI nutzt Taktiken).")


main()
