"""Kapitel ST (Strategie und Lagekarte), ST-M1: Strategievorlagen.

Eine Strategie ist die **Absicht** einer Seite vor dem Gefecht: wie viel Kraft in den Hauptstoss geht, wo er
liegt, wie breit vorgegangen wird, was zurueckgehalten wird, wie tief gestaffelt wird. Daraus macht
`MilSim::Strategy::MakePlan` einen Plan mit Streifen, Zielen, Phasenlinien und Rollen.

Entscheidung des Benutzers (CONCEPT_STRATEGY.md Paragraph 9 Nr. 2, uebernommen 2026-11-04): **je drei Vorlagen
zuerst** - Frontalstoss mit Schwerpunkt, Umfassung, Infiltration / starr vorn, Verteidigung in der Tiefe,
beweglich-verzoegernd. Die uebrigen aus Paragraph 3 kommen spaeter; sie sind Daten, also jederzeit erweiterbar.

Alle Zahlen sind Platzhalter, auf Plausibilitaet geprueft, nicht gebalanciert.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
    -script="D:/MilSimClaude/Scripts/Python/create_strategy_content.py" -unattended -nopause -nosplash
"""

import unreal

STRATEGY_PATH = "/Game/MilSim/Data/Strategies"
PROFILE_PATH = "/Game/MilSim/Data/Tactics/Profiles"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def get_or_create(path, name, cls):
    full = "{}/{}".format(path, name)
    if eal.does_asset_exist(full):
        return eal.load_asset(full)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, cls, unreal.DataAssetFactory())


def profile(name):
    """Taktisches Profil (UT-M1) als Soft-Verweis; fehlt es, bleibt das Feld leer."""
    full = "{}/{}".format(PROFILE_PATH, name)
    if not eal.does_asset_exist(full):
        log("Hinweis: Profil {} fehlt - Feld bleibt leer".format(name))
        return None
    return eal.load_asset(full)


def make_strategy(name, display, description, values):
    asset = get_or_create(STRATEGY_PATH, name, unreal.MilStrategyDefinition)
    if asset is None:
        log("FEHLER: {} liess sich nicht anlegen".format(name))
        return None
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("description", unreal.Text(description))
    for key, value in values.items():
        if value is None:
            continue
        asset.set_editor_property(key, value)
    eal.save_loaded_asset(asset)
    log("Strategie {}: {}".format(name, display))
    return asset


def main():
    if not eal.does_directory_exist(STRATEGY_PATH):
        eal.make_directory(STRATEGY_PATH)

    R = unreal.MilStrategyRole
    S = unreal.MilMainEffortSide
    P = unreal.MilStrategyPace

    bold = profile("DA_Profile_Bold")
    cautious = profile("DA_Profile_Cautious")
    standard = profile("DA_Profile_Standard")
    reserved = profile("DA_Profile_Reserved")

    created = []

    # --- Angriff ---
    created.append(make_strategy(
        "DA_Strategy_FrontalMainEffort", "Frontalstoss mit Schwerpunkt",
        "Breite Front, der Hauptstoss in der Mitte mit 60 Prozent der Kraefte, Vorbereitungsfeuer. "
        "Einfach und zuverlaessig, kostet aber Verluste im Schwerpunkt.",
        {
            "role": R.ATTACK, "lanes": 3, "main_effort_fraction": 0.6,
            "main_effort_side": S.CENTER, "reserve_fraction": 0.2, "echelons": 1,
            "screen_fraction": 0.0, "pace": P.STEADY, "preparation_fire": True,
            "phase_lines": 2, "envelopment_fraction": 0.0,
            "profile": bold, "reserve_profile": standard,
            "stalled_seconds": 180.0, "stalled_loss_fraction": 0.35,
            "abandon_strength_ratio": 0.7, "minimum_seconds": 60.0,
        }))
    created.append(make_strategy(
        "DA_Strategy_Envelopment", "Umfassung",
        "Vor der Front nur fesseln, der Hauptstoss geht ueber eine Flanke und dreht erst spaet auf das Ziel. "
        "Der Weg ist weit, dafuer trifft er den Gegner in der Flanke.",
        {
            "role": R.ATTACK, "lanes": 2, "main_effort_fraction": 0.7,
            "main_effort_side": S.RIGHT, "reserve_fraction": 0.15, "echelons": 1,
            "screen_fraction": 0.0, "pace": P.STEADY, "preparation_fire": False,
            "phase_lines": 2, "envelopment_fraction": 0.8,
            "profile": bold, "reserve_profile": standard,
            "stalled_seconds": 240.0, "stalled_loss_fraction": 0.4,
            "abandon_strength_ratio": 0.6, "minimum_seconds": 90.0,
        }))
    created.append(make_strategy(
        "DA_Strategy_Infiltration", "Infiltration",
        "Schmale Streifen, vorsichtiges Tempo, kein Vorbereitungsfeuer, Ziel in der Tiefe. "
        "Fuer unterlegene Kraefte und gedecktes Gelaende.",
        {
            "role": R.ATTACK, "lanes": 4, "main_effort_fraction": 0.4,
            "main_effort_side": S.WEAKEST_GAP, "reserve_fraction": 0.1, "echelons": 1,
            "screen_fraction": 0.15, "pace": P.CAREFUL, "preparation_fire": False,
            "phase_lines": 3, "envelopment_fraction": 0.0,
            "profile": cautious, "reserve_profile": reserved,
            "stalled_seconds": 300.0, "stalled_loss_fraction": 0.25,
            "abandon_strength_ratio": 0.5, "minimum_seconds": 120.0,
        }))

    # --- Verteidigung ---
    created.append(make_strategy(
        "DA_Strategy_ForwardDefence", "Starre Verteidigung vorn",
        "Stellungen an der vorderen Linie, kleine Reserve. Haelt Gelaende, gibt aber keinen Raum her - "
        "wenn der Gegner durchbricht, fehlt die Tiefe.",
        {
            "role": R.DEFEND, "lanes": 3, "main_effort_fraction": 0.5,
            "main_effort_side": S.CENTER, "reserve_fraction": 0.1, "echelons": 1,
            "screen_fraction": 0.0, "pace": P.STEADY, "preparation_fire": False,
            "phase_lines": 0, "envelopment_fraction": 0.0,
            "profile": standard, "reserve_profile": standard,
            "stalled_seconds": 0.0, "stalled_loss_fraction": 0.0,
            "abandon_strength_ratio": 0.0, "minimum_seconds": 60.0,
            "can_abandon": False, "can_counter_attack": True,
        }))
    created.append(make_strategy(
        "DA_Strategy_DefenceInDepth", "Verteidigung in der Tiefe",
        "Zwei Linien, die Hauptkraefte hinten, vorn nur Sicherung. Der Gegner laeuft sich in der Tiefe fest.",
        {
            "role": R.DEFEND, "lanes": 2, "main_effort_fraction": 0.5,
            "main_effort_side": S.CENTER, "reserve_fraction": 0.15, "echelons": 2,
            "screen_fraction": 0.15, "pace": P.STEADY, "preparation_fire": False,
            "phase_lines": 0, "envelopment_fraction": 0.0,
            "profile": standard, "reserve_profile": reserved,
            "stalled_seconds": 0.0, "stalled_loss_fraction": 0.0,
            "abandon_strength_ratio": 0.0, "minimum_seconds": 60.0,
            "can_abandon": False, "can_counter_attack": True,
        }))
    created.append(make_strategy(
        "DA_Strategy_MobileDefence", "Beweglich und verzoegernd",
        "Raum gegen Zeit: Wechselstellungen, grosse Reserve, nichts wird um jeden Preis gehalten. "
        "Fuer unterlegene Kraefte und Zeitgewinn.",
        {
            "role": R.DEFEND, "lanes": 3, "main_effort_fraction": 0.4,
            "main_effort_side": S.CENTER, "reserve_fraction": 0.3, "echelons": 2,
            "screen_fraction": 0.1, "pace": P.CAREFUL, "preparation_fire": False,
            "phase_lines": 0, "envelopment_fraction": 0.0,
            "profile": cautious, "reserve_profile": standard,
            "stalled_seconds": 0.0, "stalled_loss_fraction": 0.0,
            "abandon_strength_ratio": 0.0, "minimum_seconds": 45.0,
            "can_abandon": False, "can_counter_attack": True,
        }))

    ok = len([a for a in created if a is not None])
    log("Strategien: {} von {} angelegt".format(ok, len(created)))
    log("Noch von Hand in den Projekteinstellungen (Project Settings -> MilSim -> Strategy) eintragen: "
        "Strategies (alle sechs).")


main()
