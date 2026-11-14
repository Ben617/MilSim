"""KA-M7 (nachgezogen 2026-11-15): DA_OrgAI_Default bekommt DelayTactic und ObserveTactic.

War als manueller Editor-Schritt offen. Aendert nur diese beiden Felder (create_tactics_content.py setzt sie
kuenftig mit). Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/set_orgai_tactics.py" -unattended -nopause -nosplash
"""

import unreal

eal = unreal.EditorAssetLibrary


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    return tag


def main():
    ai = eal.load_asset("/Game/MilSim/Data/AI/DA_OrgAI_Default")
    if ai is None:
        raise RuntimeError("DA_OrgAI_Default fehlt")
    params = ai.get_editor_property("params")
    params.set_editor_property("delay_tactic", make_tag("MilSim.Tactic.Delay"))
    params.set_editor_property("observe_tactic", make_tag("MilSim.Tactic.Observe"))
    ai.set_editor_property("params", params)
    eal.save_loaded_asset(ai, only_if_is_dirty=False)
    check = ai.get_editor_property("params")
    unreal.log("[MilSim OrgAI] DelayTactic={} ObserveTactic={}".format(
        check.get_editor_property("delay_tactic").export_text(), check.get_editor_property("observe_tactic").export_text()))


main()
