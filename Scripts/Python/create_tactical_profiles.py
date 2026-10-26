"""Kapitel UT (Einheitentaktik), UT-M1: taktische Profilvorlagen.

Das Profil sagt, **wie** ein Verband seine Auftraege ausfuehrt. Entscheidung des Benutzers vom 2026-10-26:
Es gibt es nur als Vorlage, nicht als elf Regler je Verband - wer eine andere Mischung braucht, legt hier
eine weitere an.

Vier Vorlagen:
  Standard      - ausgewogen; der Grundwert fuer alle Verbaende ohne eigene Wahl
  Vorsichtig    - langsamer, sucht frueh Deckung, bricht bei Verlusten frueh ab
  Draufgaenger  - zuegig, nimmt Risiko, haelt lange durch
  Zurueckhaltend- Feuer halten, sehr hohe Deckungsprioritaet (Aufklaerung, Reserve)

In UT-M1 wirken vier Parameter: Aggression, CoverPriority, FireDiscipline, LossTolerance. Die uebrigen sind
hier schon gesetzt, damit die Vorlagen vollstaendig sind; sie greifen ab UT-M2.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
    -script="D:/MilSimClaude/Scripts/Python/create_tactical_profiles.py" -unattended -nopause -nosplash
"""

import unreal

PROFILE_PATH = "/Game/MilSim/Data/Tactics/Profiles"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def get_or_create(path, name, cls):
    full = "{}/{}".format(path, name)
    if eal.does_asset_exist(full):
        return eal.load_asset(full)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, cls, unreal.DataAssetFactory())


def make_profile(name, display, description, values):
    asset = get_or_create(PROFILE_PATH, name, unreal.MilTacticalProfile)
    if asset is None:
        log("FEHLER: {} liess sich nicht anlegen".format(name))
        return None
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("description", unreal.Text(description))
    for key, value in values.items():
        asset.set_editor_property(key, value)
    eal.save_loaded_asset(asset)
    log("Profil {}: {}".format(name, display))
    return asset


def main():
    if not eal.does_directory_exist(PROFILE_PATH):
        eal.make_directory(PROFILE_PATH)

    A = unreal.MilAggression
    C = unreal.MilCoverPriority
    F = unreal.MilFireDiscipline
    L = unreal.MilLossTolerance
    Au = unreal.MilAutonomy
    Fo = unreal.MilFormationDiscipline
    Co = unreal.MilContactBehavior
    Ch = unreal.MilCohesion
    Am = unreal.MilAmmoDiscipline
    Fl = unreal.MilFlankReaction
    No = unreal.MilNoContactBehavior

    created = []
    created.append(make_profile(
        "DA_Profile_Standard", "Standard",
        "Ausgewogen. Gilt fuer jeden Verband, der nichts anderes gewaehlt hat.",
        {
            "aggression": A.BALANCED, "cover_priority": C.NORMAL,
            "fire_discipline": F.FIRE_AT_WILL, "loss_tolerance": L.NORMAL,
            "autonomy": Au.NORMAL, "formation_discipline": Fo.NORMAL,
            # Angreifen, nicht nur binden: Das Standardprofil muss das bisherige Verhalten abbilden - ein
            # Verband ohne eigene Wahl soll sich genauso verhalten wie vor Kapitel UT.
            "contact_behavior": Co.ATTACK, "cohesion": Ch.WAIT_FOR_GROUP,
            "ammo_discipline": Am.NORMAL, "flank_reaction": Fl.REPORT,
            "no_contact_behavior": No.CONTINUE,
        }))
    created.append(make_profile(
        "DA_Profile_Cautious", "Vorsichtig",
        "Geht bedaechtig vor, sucht frueh Deckung und bricht bei Verlusten frueh ab. "
        "Fuer Verbaende, die erhalten bleiben sollen.",
        {
            "aggression": A.CAUTIOUS, "cover_priority": C.HIGH,
            "fire_discipline": F.AIMED, "loss_tolerance": L.LOW,
            "autonomy": Au.NORMAL, "formation_discipline": Fo.NORMAL,
            "contact_behavior": Co.OBSERVE, "cohesion": Ch.WAIT_FOR_EACH,
            "ammo_discipline": Am.SPARING, "flank_reaction": Fl.WITHDRAW,
            "no_contact_behavior": No.HOLD,
        }))
    created.append(make_profile(
        "DA_Profile_Bold", "Draufgaenger",
        "Zuegig, nimmt Risiko in Kauf und haelt lange durch. Fuer den Schwerpunkt eines Angriffs.",
        {
            "aggression": A.AGGRESSIVE, "cover_priority": C.LOW,
            "fire_discipline": F.FIRE_AT_WILL, "loss_tolerance": L.HIGH,
            "autonomy": Au.INDEPENDENT, "formation_discipline": Fo.LOOSE,
            "contact_behavior": Co.ATTACK, "cohesion": Ch.CONTINUE,
            "ammo_discipline": Am.HEAVY, "flank_reaction": Fl.TURN,
            "no_contact_behavior": No.CONTINUE,
        }))
    created.append(make_profile(
        "DA_Profile_Reserved", "Zurueckhaltend",
        "Haelt das Feuer und bleibt moeglichst ungesehen. Fuer Aufklaerung und Reserven.",
        {
            "aggression": A.CAUTIOUS, "cover_priority": C.VERY_HIGH,
            "fire_discipline": F.HOLD_FIRE, "loss_tolerance": L.LOW,
            "autonomy": Au.STRICT, "formation_discipline": Fo.STRICT,
            "contact_behavior": Co.AVOID, "cohesion": Ch.WAIT_FOR_EACH,
            "ammo_discipline": Am.SPARING, "flank_reaction": Fl.WITHDRAW,
            "no_contact_behavior": No.RALLY,
        }))

    ok = len([a for a in created if a is not None])
    log("Taktische Profile: {} von {} angelegt".format(ok, len(created)))
    log("Noch von Hand in den Projekteinstellungen (Project Settings -> MilSim) eintragen: "
        "TacticalProfiles (alle vier) und DefaultTacticalProfile (DA_Profile_Standard).")


main()
