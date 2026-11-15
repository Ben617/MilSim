#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilForceSelect.h"
#include "MilForceSelectModel.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel EA (EA-M3/EA-M3a): Menueablauf der Einheitenauswahl ueber das Modell, das auch SMilForceSelect benutzt.
// Blau: Deutschland -> Heer -> Panzertruppe -> Zug, dazu ueber die Suche ein Kampfhubschrauber (Fenster Luft);
// Rot: Russland -> Heer -> Mot-Schuetzen. Punkte der Seite = Kraefte + Bau-Punkte. Das Gefecht startet mit genau
// diesen Kraeften, das Budget kommt in der Aufstellung an.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilForceSelectFlowTest, "MilSim.Game.Integration.ForceSelectFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilForceSelectFlowTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ForceSelect;
	auto T = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); };
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	const TSharedRef<FMilScenarioSetup> Setup = MakeShared<FMilScenarioSetup>(FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString()));
	Setup->bGenerateWorld = true;
	Setup->World.Seed = 559;
	Setup->World.SizeMetersX = 1500.f;
	Setup->World.SizeMetersY = 1500.f;
	Setup->World.SettlementsPerSqKm = 0.f;
	Setup->Options.bPlacementPhase = true;

	// --- Blau
	FMilForceSelectModel Blue;
	Blue.Rebuild(Setup->Sides[0].Faction);
	Blue.SetNation(T(TEXT("MilSim.Nation.Germany")));
	TArray<FGameplayTag> Services;
	Blue.GetServices(Services);
	TestTrue(TEXT("DEU: Heer und Weltraum angeboten"), Services.Contains(T(TEXT("MilSim.Service.Army"))) && Services.Contains(T(TEXT("MilSim.Service.Space"))));
	Blue.SetService(T(TEXT("MilSim.Service.Army")));
	Blue.SetBranch(T(TEXT("MilSim.Branch.Armor")));
	TArray<FEchelonChoice> Choices;
	Blue.GetEchelons(Choices);
	TestFalse(TEXT("Panzertruppe: Division nicht waehlbar"), Choices.ContainsByPredicate([&](const FEchelonChoice& C)
	{
		return C.Echelon == T(TEXT("MilSim.Echelon.Division")) && C.State == EEchelonState::Available;
	}));
	Blue.SetEchelon(T(TEXT("MilSim.Echelon.Platoon")));
	TArray<int32> Visible;
	Blue.GetVisible(Visible);
	if (!TestTrue(TEXT("DEU Panzerzug angeboten"), !Visible.IsEmpty()))
	{
		return false;
	}
	for (const int32 k : Visible)
	{
		const FEntry& Entry = Blue.GetItems()[k].Entry;
		TestTrue(*FString::Printf(TEXT("%s: Staat, Gattung, Groesse passen"), *Entry.Label), Entry.Nation == T(TEXT("MilSim.Nation.Germany"))
			&& Entry.Branch == T(TEXT("MilSim.Branch.Armor")) && Entry.Echelon == T(TEXT("MilSim.Echelon.Platoon")));
	}
	Blue.Add(Setup->Sides[0], Visible[0]);
	Blue.Add(Setup->Sides[0], Visible[0]);	// zweimal = Anzahl 2
	TestTrue(TEXT("Panzerzug zweimal = ein Eintrag mit Anzahl 2"), Setup->Sides[0].Forces.Num() == 1 && Setup->Sides[0].Forces[0].Count == 2);
	TestEqual(TEXT("Panzerzug im Fenster Land"), Blue.WindowOf(Setup->Sides[0].Forces[0]), T(TEXT("MilSim.Service.Army")));
	Blue.SetSearch(TEXT("tiger"));
	Blue.GetVisible(Visible);
	if (TestTrue(TEXT("Suche findet den Tiger"), !Visible.IsEmpty()))
	{
		Blue.Add(Setup->Sides[0], Visible[0]);
		TestEqual(TEXT("Tiger im Fenster Luft"), Blue.WindowOf(Setup->Sides[0].Forces.Last()), T(TEXT("MilSim.Service.AirForce")));
	}
	Blue.SetSearch(TEXT(""));
	const float ForcesOnly = Blue.SidePoints(Setup->Sides[0]);
	Setup->Sides[0].FortificationPoints = 100;
	TestEqual(TEXT("EA-M3a: Punkte = Kraefte + Bau-Punkte"), Blue.SidePoints(Setup->Sides[0]),
		ForcesOnly + 100.f / Settings->FortificationPointsPerForcePoint, 0.01f);

	// --- Rot
	FMilForceSelectModel Red;
	Red.Rebuild(Setup->Sides[1].Faction);
	Red.SetNation(T(TEXT("MilSim.Nation.Russia")));
	Red.SetService(T(TEXT("MilSim.Service.Army")));
	Red.SetBranch(T(TEXT("MilSim.Branch.Mechanized")));
	Red.GetVisible(Visible);
	if (!TestTrue(FString::Printf(TEXT("RUS Mot-Schuetzen (%s) angeboten"), *EchelonName(Red.GetEchelon())), !Visible.IsEmpty()))
	{
		return false;
	}
	Red.Add(Setup->Sides[1], Visible[0]);
	Setup->Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
	TestEqual(TEXT("Staat Rot in der Aufstellung"), Setup->Sides[1].Nation, T(TEXT("MilSim.Nation.Russia")));

	// --- Gefecht mit genau diesen Kraeften
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Setup]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !Instance)
		{
			return false;
		}
		Instance->SetEditedWorld(nullptr);
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(*Setup, &Error)))
		{
			return true;
		}
		int32 Expected[2] = { 0, 0 };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (const FMilScenarioForce& Force : Setup->Sides[Side].Forces)
			{
				Expected[Side] += Force.Count;
			}
			TestEqual(FString::Printf(TEXT("Seite %d: genau die gewaehlten Verbaende"), Side), Scenario->GetSideOrgs(Side).Num(), Expected[Side]);
		}
		TestEqual(TEXT("Bau-Punkte in der Aufstellung"), Scenario->GetFortBudget(0), 100.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
