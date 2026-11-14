#include "Misc/AutomationTest.h"
#include "MilCommandBarLayout.h"
#include "MilGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Aufteilung der Befehlsleisten (Vorgabe des Benutzers 2026-11-11): allgemeine Befehle rechts, einheitenspezifische
// unten. Geprueft wird die Zuordnung: jeder Befehl der bisherigen Leiste hat genau einen Bereich, die Beispiele des
// Benutzers stehen dort, wo er sie haben wollte, und die Leisten zeigen nur, was die Auswahl kann.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandBarLayoutTest, "MilSim.Game.CommandBar.Layout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandBarLayoutTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::CommandBar;

	// 1) Jeder Befehl der bisherigen Leiste hat einen Platz (Bauen, Zusatzwaffen, Taktik und Formation stehen
	//    nicht in der Tabelle, sondern kommen je Auswahl dynamisch in den speziellen Bereich)
	const FGameplayTag OldBar[] = {
		MilSimTags::Command_Stop, MilSimTags::Command_Hold, MilSimTags::Command_Observe, MilSimTags::Command_Withdraw,
		MilSimTags::Command_Reload, MilSimTags::Command_FormTeam, MilSimTags::Command_Mount, MilSimTags::Command_SwitchSeat,
		MilSimTags::Command_Dismount, MilSimTags::Command_Load, MilSimTags::Command_Unload, MilSimTags::Command_FormTaskForce,
		MilSimTags::Command_RestoreOrg, MilSimTags::Command_Unhitch, MilSimTags::Command_ToggleRelocate, MilSimTags::Command_RecoverBridge,
		MilSimTags::Command_SetPosture, MilSimTags::Command_SetROE, MilSimTags::Command_Suppress, MilSimTags::Command_Neutralize,
		MilSimTags::Command_Grenade, MilSimTags::Command_Smoke, MilSimTags::Command_Occupy, MilSimTags::Command_ClearBuilding,
		MilSimTags::Command_AttachOrg, MilSimTags::Command_Tow, MilSimTags::Command_LayBridge, MilSimTags::Command_Assembly,
		MilSimTags::Command_Secure, MilSimTags::Command_Fortify, MilSimTags::Command_Recon, MilSimTags::Command_Rally,
		MilSimTags::Command_Reserve, MilSimTags::Command_Delay, MilSimTags::Command_CloseCombat,
		MilSimTags::Command_Resupply, MilSimTags::Command_Repair, MilSimTags::Command_ClearLane, MilSimTags::Command_Defuse,
		MilSimTags::Command_Extinguish, MilSimTags::Command_PlaceIED, MilSimTags::Command_Detonate, MilSimTags::Command_LayMines };
	for (const FGameplayTag& Command : OldBar)
	{
		TestTrue(FString::Printf(TEXT("%s hat einen Platz in der Leiste"), *Command.ToString()), HasEntry(Command));
	}

	// FU-M1: Feueranforderung steht im Panel Feuerunterstuetzung, nicht in der Leiste
	TestFalse(TEXT("Feueranforderung nicht in der Leiste"), HasEntry(MilSimTags::Command_FireMission));

	// 2) Ein Befehl steht nie in beiden Bereichen
	TMap<FGameplayTag, EMilBarSection> SectionOfCommand;
	for (const FMilBarEntry& Entry : GetEntries())
	{
		TestTrue(TEXT("jeder Eintrag hat eine Beschriftung"), FCString::Strlen(Entry.Label) > 0);
		if (const EMilBarSection* Seen = SectionOfCommand.Find(Entry.Command))
		{
			TestEqual(FString::Printf(TEXT("%s nur in einem Bereich"), *Entry.Command.ToString()), static_cast<int32>(*Seen), static_cast<int32>(SectionOf(Entry.Group)));
		}
		SectionOfCommand.Add(Entry.Command, SectionOf(Entry.Group));
	}

	// 3) Die Beispiele des Benutzers: Bewegen und Haltung rechts, Pionier- und Fahrzeugbefehle unten
	auto Section = [&](const FGameplayTag& Command) { const EMilBarSection* S = SectionOfCommand.Find(Command); return S ? *S : EMilBarSection::General; };
	for (const FGameplayTag& Command : { MilSimTags::Command_Move.GetTag(), MilSimTags::Command_Stop.GetTag(), MilSimTags::Command_SetPosture.GetTag(),
		MilSimTags::Command_SetROE.GetTag(), MilSimTags::Command_Hold.GetTag() })
	{
		TestEqual(FString::Printf(TEXT("%s rechts (allgemein)"), *Command.ToString()), static_cast<int32>(Section(Command)), static_cast<int32>(EMilBarSection::General));
	}
	for (const FGameplayTag& Command : { MilSimTags::Command_LayMines.GetTag(), MilSimTags::Command_ClearLane.GetTag(), MilSimTags::Command_Mount.GetTag(),
		MilSimTags::Command_Dismount.GetTag(), MilSimTags::Command_Occupy.GetTag() })
	{
		TestEqual(FString::Printf(TEXT("%s unten (speziell)"), *Command.ToString()), static_cast<int32>(Section(Command)), static_cast<int32>(EMilBarSection::Specific));
	}
	int32 Postures = 0;
	for (const FMilBarEntry& Entry : GetEntries())
	{
		Postures += Entry.Command == MilSimTags::Command_SetPosture ? 1 : 0;
	}
	TestEqual(TEXT("Stehen, Knien, Liegen"), Postures, 3);

	// 4) Gezeigt wird nur, was die Auswahl kann: Infanterie zu Fuss gegen Pioniere
	FGameplayTagContainer Infantry;
	for (const FGameplayTag& Tag : { MilSimTags::Command_Move.GetTag(), MilSimTags::Command_Stop.GetTag(), MilSimTags::Command_SetPosture.GetTag(),
		MilSimTags::Command_Grenade.GetTag(), MilSimTags::Command_Mount.GetTag() })
	{
		Infantry.AddTag(Tag);
	}
	FGameplayTagContainer Pioneers = Infantry;
	Pioneers.AddTag(MilSimTags::Command_LayMines);
	Pioneers.AddTag(MilSimTags::Command_ClearLane);
	TArray<const FMilBarEntry*> General, SpecificInfantry, SpecificPioneers, SpecificNoAP;
	CollectEntries(EMilBarSection::General, Infantry, true, General);
	CollectEntries(EMilBarSection::Specific, Infantry, true, SpecificInfantry);
	CollectEntries(EMilBarSection::Specific, Pioneers, true, SpecificPioneers);
	CollectEntries(EMilBarSection::Specific, Pioneers, false, SpecificNoAP);
	auto Contains = [](const TArray<const FMilBarEntry*>& List, const FGameplayTag& Command)
	{
		return List.ContainsByPredicate([&Command](const FMilBarEntry* E) { return E->Command == Command; });
	};
	TestTrue(TEXT("Infanterie rechts: Bewegen"), Contains(General, MilSimTags::Command_Move));
	TestTrue(TEXT("Infanterie rechts: Haltung"), Contains(General, MilSimTags::Command_SetPosture));
	TestFalse(TEXT("Infanterie rechts: keine Handgranate"), Contains(General, MilSimTags::Command_Grenade));
	TestTrue(TEXT("Infanterie unten: Handgranate, Aufsitzen"), Contains(SpecificInfantry, MilSimTags::Command_Grenade) && Contains(SpecificInfantry, MilSimTags::Command_Mount));
	TestFalse(TEXT("Infanterie unten: keine Pionierbefehle"), Contains(SpecificInfantry, MilSimTags::Command_LayMines));
	TestTrue(TEXT("Pioniere unten: Minen und Gasse"), Contains(SpecificPioneers, MilSimTags::Command_LayMines) && Contains(SpecificPioneers, MilSimTags::Command_ClearLane));
	TestEqual(TEXT("ohne Schuetzenminen im Szenario eine Minenart weniger"), SpecificNoAP.Num(), SpecificPioneers.Num() - 1);
	// nach Gruppen geordnet (eine Zeile je Gruppe)
	for (int32 k = 1; k < SpecificPioneers.Num(); ++k)
	{
		TestTrue(TEXT("nach Gruppe geordnet"), SpecificPioneers[k - 1]->Group <= SpecificPioneers[k]->Group);
	}
	return true;
}

#endif
