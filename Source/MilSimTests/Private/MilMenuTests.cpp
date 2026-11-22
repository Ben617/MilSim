#include "Misc/AutomationTest.h"
#include "HAL/FileManager.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCrewSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilScenarioSettingsActor.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilMenuGameMode.h"
#include "GameFramework/GameModeBase.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilAirSupportSubsystem.h"
#include "MilVehicleDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel F1 Menue "Gefechtsaufstellung" (docs/CONCEPT_MENU.md)

namespace MilMenuTest
{
	FString OrgPath(const TCHAR* Name) { return FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name); }

	FMilScenarioForce Force(const TCHAR* Name, int32 Count, bool bMounted = true)
	{
		FMilScenarioForce F;
		F.Template = OrgPath(Name);
		F.Count = Count;
		F.bMounted = bMounted;
		return F;
	}

	// Testkarte L_Phase1_Test: Navmesh etwa +-100 m; Blau im Westen (Front nach Osten), Rot im Osten
	UMilMapInfo* MakeTestMap()
	{
		UMilMapInfo* Map = NewObject<UMilMapInfo>(GetTransientPackage(), NAME_None, RF_Transient);
		Map->DisplayName = FText::FromString(TEXT("Testkarte"));
		Map->MapPackage = TEXT("/Game/MilSim/Maps/L_Phase1_Test");
		FMilDeploymentZone& Blue = Map->Zones.AddDefaulted_GetRef();
		Blue.Name = TEXT("West"); Blue.Side = 0; Blue.Center = FVector2D(-6000.f, 0.f); Blue.HalfExtent = FVector2D(2500.f, 7000.f); Blue.FacingYaw = 0.f;
		FMilDeploymentZone& Red = Map->Zones.AddDefaulted_GetRef();
		Red.Name = TEXT("Ost"); Red.Side = 1; Red.Center = FVector2D(6000.f, 0.f); Red.HalfExtent = FVector2D(2500.f, 7000.f); Red.FacingYaw = 180.f;
		return Map;
	}
}

// F1-M1: Szenariobeschreibung - JSON hin und zurueck, Staerke/Punkte, zusammenhaengendes Aufstellen, Baukasten-Pruefung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilScenarioSetupTest, "MilSim.Core.Menu.ScenarioSetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilScenarioSetupTest::RunTest(const FString& Parameters)
{
	using namespace MilMenuTest;
	FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT("/Game/MilSim/Data/Maps/DA_Map_Land.DA_Map_Land"));
	Setup.Sides[0].Forces = { Force(TEXT("DA_Org_PzGrenKp"), 2), Force(TEXT("DA_Org_PzKp"), 1) };
	Setup.Sides[1].Forces = { Force(TEXT("DA_Org_RedMotSchtzBtl"), 1) };
	Setup.Options.bWounding = true;
	Setup.Options.Victory = EMilVictoryCondition::TimeLimit;
	FString Json;
	TestTrue(TEXT("JSON geschrieben"), MilSim::Scenario::ToJson(Setup, Json));
	FMilScenarioSetup Back;
	TestTrue(TEXT("JSON gelesen"), MilSim::Scenario::FromJson(Json, Back));
	TestTrue(TEXT("Aufstellung unveraendert"), Back.MapInfo == Setup.MapInfo && Back.Sides.Num() == 2 && Back.Sides[0].Forces.Num() == 2
		&& Back.Sides[0].Forces[0].Count == 2 && Back.Sides[1].AIOrder == EMilScenarioAIOrder::Attack && Back.Options.bWounding
		&& Back.Options.Victory == EMilVictoryCondition::TimeLimit && Back.Sides[1].Faction == Setup.Sides[1].Faction);
	// Staerke und Punkte
	const UMilOrgTemplate* PzBtl = LoadObject<UMilOrgTemplate>(nullptr, *OrgPath(TEXT("DA_Org_PzBtl")));
	if (TestNotNull(TEXT("PzBtl"), PzBtl))
	{
		const FMilForceStrength Strength = MilSim::Scenario::ComputeStrength(*PzBtl);
		const int32 Tanks = Strength.VehiclesByRole.FindRef(FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.MBT")));
		TestEqual(TEXT("PzBtl: 44 Kampfpanzer"), Tanks, 44);
		TestTrue(FString::Printf(TEXT("PzBtl: Soldaten %d, Punkte %.0f"), Strength.Soldiers, Strength.Points), Strength.Soldiers > 150 && Strength.Points > Strength.Soldiers);
	}
	// Zusammenhaengend: drei Verbaende im Raum, nebeneinander, ohne Ueberlappung
	FMilDeploymentZone Zone;
	Zone.Center = FVector2D(1000.f, 2000.f);
	Zone.HalfExtent = FVector2D(10000.f, 20000.f);
	Zone.FacingYaw = 90.f;
	const TArray<FVector2D> Footprints = { FVector2D(4000.f, 9000.f), FVector2D(4000.f, 9000.f), FVector2D(3000.f, 6000.f) };
	TArray<FVector> Centers;
	MilSim::Scenario::LayoutContiguous(Zone, Footprints, Centers);
	TestEqual(TEXT("je Verband ein Ort"), Centers.Num(), 3);
	bool bInside = true, bApart = true;
	for (int32 i = 0; i < Centers.Num(); ++i)
	{
		bInside &= FMath::Abs(Centers[i].X - Zone.Center.X) <= Zone.HalfExtent.Y && FMath::Abs(Centers[i].Y - Zone.Center.Y) <= Zone.HalfExtent.X;
		for (int32 j = i + 1; j < Centers.Num(); ++j)
		{
			bApart &= FVector::Dist2D(Centers[i], Centers[j]) >= (Footprints[i].Y + Footprints[j].Y) * 0.5f;
		}
	}
	TestTrue(TEXT("im Raum"), bInside);
	TestTrue(TEXT("nebeneinander ohne Ueberlappung"), bApart);
	// Abstand zum Gegner: wenige Verbaende stehen am hinteren Rand des Raums (nicht an der Front)
	const FTransform Frame(FRotator(0.f, Zone.FacingYaw, 0.f), FVector(Zone.Center.X, Zone.Center.Y, 0.f));
	float Front = -TNumericLimits<float>::Max();
	for (const FVector& Center : Centers)
	{
		Front = FMath::Max(Front, static_cast<float>(Frame.InverseTransformPosition(Center).X));
	}
	TestTrue(FString::Printf(TEXT("am hinteren Rand aufgestellt (vorderster Verband %.0f cm vor der Raummitte, Raumtiefe +-%.0f)"), Front, Zone.HalfExtent.X),
		Front < 0.f);
	// Baukasten: Kampfgruppe aus zwei PzGrenKp und einer PzKp gueltig, Kompanie unter Kompanie ungueltig
	FMilCustomForce Custom;
	Custom.Name = TEXT("Test-Kampfgruppe");
	Custom.ShortName = TEXT("KpfGrp T");
	Custom.Branch = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.Mechanized"), false);
	Custom.Echelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Battalion"));
	Custom.Children = { { OrgPath(TEXT("DA_Org_PzGrenKp")), 2, FGameplayTag() }, { OrgPath(TEXT("DA_Org_PzKp")), 1, FGameplayTag() } };
	FString Error;
	TestTrue(FString::Printf(TEXT("Kampfgruppe gueltig (%s)"), *Error), MilSim::Scenario::ValidateCustomForce(Custom, &Error));
	const UMilOrgTemplate* Built = MilSim::Scenario::BuildCustomTemplate(Custom, GetTransientPackage());
	TestTrue(TEXT("Template aus dem Baukasten"), Built && Built->Children.Num() == 2 && Built->ShortName == Custom.ShortName);
	FMilCustomForce Wrong = Custom;
	Wrong.Echelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Company"));
	TestFalse(TEXT("Kompanie unter Kompanie ungueltig"), MilSim::Scenario::ValidateCustomForce(Wrong));
	return true;
}

// ND-M6: Liegeplatz beim Aufstellen - Schiffe kommen auf Wasser mit genug Tiefe statt an Land
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilShipBerthTest, "MilSim.Core.Menu.ShipBerth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilShipBerthTest::RunTest(const FString& Parameters)
{
	// Kueste bei X = 0: dahinter (X > 0) Land, davor wird das Wasser alle 100 m um 1 m tiefer
	auto Depth = [](const FVector& P) { return P.X >= 0.0 ? 0.f : static_cast<float>(-P.X / 100.0); };
	FVector Berth;
	const FVector OnLand(50000.f, 0.f, 0.f);
	TestTrue(TEXT("Platz fuer 4,5 m Tiefgang gefunden"), MilSim::Scenario::FindShipBerth(Depth, OnLand, 450.f, 7000.f, 3000000.f, Berth));
	TestTrue(TEXT("Mitte und Bug/Heck haben 4,5 m Wasser"), Depth(Berth) >= 450.f && Depth(Berth + FVector(7000.f, 0.f, 0.f)) >= 450.f);
	TestTrue(TEXT("Platz liegt nahe an der Kueste (unter 1,5 km vom Start)"), FVector::Dist2D(Berth, OnLand) < 150000.f);
	FVector Unchanged(1.f, 2.f, 3.f);
	const FVector AtSea(-200000.f, 0.f, 0.f);
	TestTrue(TEXT("schon auf tiefem Wasser: bleibt, wo es ist"), MilSim::Scenario::FindShipBerth(Depth, AtSea, 450.f, 7000.f, 3000000.f, Unchanged)
		&& Unchanged.Equals(AtSea));
	auto Dry = [](const FVector&) { return 0.f; };
	FVector Kept(1.f, 2.f, 3.f);
	TestFalse(TEXT("ohne Wasser kein Platz"), MilSim::Scenario::FindShipBerth(Dry, OnLand, 450.f, 7000.f, 3000000.f, Kept));
	TestTrue(TEXT("ohne Platz bleibt das Ergebnis unveraendert"), Kept.Equals(FVector(1.f, 2.f, 3.f)));
	return true;
}

// F1-M1: Aufbau im Spiel - Kraefte zusammenhaengend im Raum, aufgesessen, KI-Auftrag, Optionen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilScenarioBuilderTest, "MilSim.Game.Integration.ScenarioBuilder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilScenarioBuilderTest::RunTest(const FString& Parameters)
{
	using namespace MilMenuTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		UMilMapInfo* Map = MakeTestMap();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_Platoon"), 2), Force(TEXT("DA_Org_TankPlatoon"), 1) };
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Squad"), 2) };
		Setup.Options.bWounding = true;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(2);
		TestEqual(TEXT("Blau: drei Verbaende"), Scenario->GetSideOrgs(0).Num(), 3);
		TestEqual(TEXT("Rot: zwei Verbaende"), Scenario->GetSideOrgs(1).Num(), 2);
		const FMilOrganizationModel& Model = W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		// zusammenhaengend im eigenen Raum
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FMilDeploymentZone& Zone = *Map->FindZone(Side);
			int32 Outside = 0, Total = 0;
			for (const FMilOrgId Org : Scenario->GetSideOrgs(Side))
			{
				TArray<FMilUnitId> Units;
				Model.CollectUnitsRecursive(Org, Units);
				for (const FMilUnitId U : Units)
				{
					const FVector L = Store.FindTransform(U)->Location;
					++Total;
					Outside += FMath::Abs(L.X - Zone.Center.X) > Zone.HalfExtent.X + 1500.f || FMath::Abs(L.Y - Zone.Center.Y) > Zone.HalfExtent.Y + 1500.f ? 1 : 0;
				}
			}
			TestTrue(FString::Printf(TEXT("Seite %d im Aufstellungsraum (%d von %d ausserhalb)"), Side, Outside, Total), Total > 0 && Outside == 0);
		}
		// Panzerzug aufgesessen
		TArray<FMilUnitId> TankCrews;
		Model.CollectUnitsRecursive(Scenario->GetSideOrgs(0)[2], TankCrews);
		int32 Mounted = 0;
		for (const FMilUnitId U : TankCrews) { Mounted += W->GetSubsystem<UMilCrewSubsystem>()->IsMounted(U) ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Panzerzug aufgesessen (%d/%d)"), Mounted, TankCrews.Num()), TankCrews.Num() > 0 && Mounted == TankCrews.Num());
		// KI greift an: Rot hat Auftraege
		int32 WithOrder = 0, RedUnits = 0;
		for (const FMilOrgId Org : Scenario->GetSideOrgs(1))
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			for (const FMilUnitId U : Units) { ++RedUnits; WithOrder += Store.FindOrderState(U)->CurrentCommand.IsValid() ? 1 : 0; }
		}
		TestTrue(FString::Printf(TEXT("Rot hat Angriffsauftraege (%d/%d)"), WithOrder, RedUnits), WithOrder > 0);
		const AMilScenarioSettingsActor* Settings = AMilScenarioSettingsActor::Find(W);
		TestTrue(TEXT("Optionen uebernommen (Verwundung)"), Settings && Settings->bWounding);
		// Siegbedingung: Rot ausgeschaltet -> Sieg
		TestTrue(TEXT("Anfangsstaerke erfasst"), Scenario->GetInitialStrength(0) > 0 && Scenario->GetInitialStrength(1) > 0);
		for (const FMilOrgId Org : Scenario->GetSideOrgs(1))
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			for (const FMilUnitId U : Units) { W->GetSubsystem<UMilUnitSubsystem>()->ApplyDamage(U, 1000.f); }
		}
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(2);
		Scenario->EvaluateVictory();
		TestTrue(FString::Printf(TEXT("Sieg erkannt (%s)"), *Scenario->GetResultText()), Scenario->IsDecided() && Scenario->GetWinner() == 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// F1-M2: Menuekarte (Spielmodus, Menue) und Ablauf Menue -> Gefecht: Start oeffnet die Karte, die Aufstellung wird aufgebaut, die Spawner
// der Karte bleiben aus
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMenuFlowTest, "MilSim.Game.Integration.MenuFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMenuFlowTest::RunTest(const FString& Parameters)
{
	using namespace MilMenuTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Menuekarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_MainMenu"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (!PC)
		{
			return false;
		}
		TestTrue(TEXT("Menue-Spielmodus"), W->GetAuthGameMode() && W->GetAuthGameMode()->IsA<AMilMenuGameMode>());
		TestTrue(TEXT("Menue-Steuerung"), PC->IsA<AMilMenuPlayerController>());
		UMilGameInstance* GameInstance = Cast<UMilGameInstance>(W->GetGameInstance());
		if (!TestNotNull(TEXT("Spielinstanz UMilGameInstance"), GameInstance))
		{
			return true;
		}
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT("/Game/MilSim/Data/Maps/DA_Map_Test.DA_Map_Test"));
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_Platoon"), 1) };
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Squad"), 1) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		FString Error;
		TestTrue(FString::Printf(TEXT("Gefecht gestartet (%s)"), *Error), GameInstance->StartScenario(Setup, &Error));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Frames = MakeShared<int32>(0)]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		const UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		if (++(*Frames) < 600 && !(Scenario && Scenario->IsBuilt()))
		{
			return false;
		}
		if (!TestTrue(TEXT("Aufstellung in der Testkarte aufgebaut"), Scenario && Scenario->IsBuilt()))
		{
			return true;
		}
		TestTrue(TEXT("Testkarte geladen"), W->GetMapName().Contains(TEXT("L_Phase1_Test")));
		const int32 Built = Scenario->GetInitialStrength(0) + Scenario->GetInitialStrength(1);
		const int32 All = W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num();
		TestEqual(TEXT("nur die Kraefte der Aufstellung (Spawner der Karte aus)"), All, Built);
		TestEqual(TEXT("Blau: ein Zug"), Scenario->GetSideOrgs(0).Num(), 1);
		if (UMilGameInstance* GameInstance = Cast<UMilGameInstance>(W->GetGameInstance()))
		{
			GameInstance->ClearPendingSetup();
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// F1-M4/M5: eigene Gliederung aus dem Baukasten im Gefecht (JSON -> Template -> Verband mit Unterverbaenden), Siegbedingung Zeitlimit
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCustomForceScenarioTest, "MilSim.Game.Integration.CustomForceScenario",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCustomForceScenarioTest::RunTest(const FString& Parameters)
{
	using namespace MilMenuTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		// eigene Gliederung: Zug-Kompanie aus zwei Zuegen und einem Panzerzug
		FMilCustomForce Custom;
		Custom.Name = TEXT("Testverband Baukasten");
		Custom.ShortName = TEXT("TstKp");
		Custom.Branch = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.Infantry"));
		Custom.Echelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Company"));
		Custom.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Custom.Children = { { OrgPath(TEXT("DA_Org_Platoon")), 2, FGameplayTag() }, { OrgPath(TEXT("DA_Org_TankPlatoon")), 1, FGameplayTag() } };
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Baukasten gueltig (%s)"), *Error), MilSim::Scenario::ValidateCustomForce(Custom, &Error))
			|| !TestTrue(TEXT("gespeichert"), MilSim::Scenario::SaveCustomForce(Custom)))
		{
			return true;
		}
		TestTrue(TEXT("in der Liste der eigenen Gliederungen"), MilSim::Scenario::ListCustomForces().Contains(Custom.Name));
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		FMilScenarioForce Own;
		Own.CustomForce = Custom.Name;
		Setup.Sides[0].Forces = { Own };
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Squad"), 1) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::None;
		Setup.Options.Victory = EMilVictoryCondition::TimeLimit;
		Setup.Options.TimeLimitMinutes = 1.f;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		TestTrue(TEXT("Aufbau"), Scenario->BuildScenario(Setup, *MakeTestMap(), &Error));
		const FMilOrganizationModel& Model = W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		if (TestEqual(TEXT("eigener Verband erzeugt"), Scenario->GetSideOrgs(0).Num(), 1))
		{
			const FMilOrgNode* Node = Model.FindOrg(Scenario->GetSideOrgs(0)[0]);
			TestTrue(FString::Printf(TEXT("drei Unterverbaende (%d)"), Node ? Node->Children.Num() : -1), Node && Node->Children.Num() == 3);
			TestEqual(TEXT("Kurzname aus dem Baukasten"), Node ? Node->ShortName : FString(), Custom.ShortName);
		}
		// Zeitlimit 1 min: danach entschieden (keine Verluste -> unentschieden)
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(1250);
		Scenario->EvaluateVictory();
		TestTrue(FString::Printf(TEXT("Zeitlimit entschieden (%s)"), *Scenario->GetResultText()), Scenario->IsDecided());
		IFileManager::Get().Delete(*(MilSim::Scenario::CustomForceDirectory() / Custom.Name + TEXT(".json"))); // Testdatei entfernen
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// F1-M6: Standardformationen und Reihenfolge beim Aufstellen (Kampftruppen vorn, Versorgung hinten) sowie Platzierungsphase
// (Simulation haelt an, eigene Verbaende lassen sich im eigenen Raum versetzen, fremde nicht)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlacementPhaseTest, "MilSim.Game.Integration.PlacementPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPlacementPhaseTest::RunTest(const FString& Parameters)
{
	using namespace MilMenuTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	// Reihenfolge und Standardformation (rein, ohne Welt)
	auto Order = [this](const TCHAR* Name)
	{
		const UMilOrgTemplate* T = LoadObject<UMilOrgTemplate>(nullptr, *OrgPath(Name));
		return T ? MilSim::Scenario::DeploymentOrder(*T) : -1;
	};
	TestTrue(TEXT("Kampftruppen vor der Versorgung"), Order(TEXT("DA_Org_PzGrenKp")) < Order(TEXT("DA_Org_VersBtl")));
	TestTrue(TEXT("Artillerie hinter den Kampftruppen"), Order(TEXT("DA_Org_PzKp")) < Order(TEXT("DA_Org_ArtBtl")));
	// Aufstellung: nur Trupp/Gruppe (nur Soldaten) im Keil, ab dem Zug die Unterverbaende nebeneinander
	TestTrue(TEXT("Trupp im Keil"), MilSim::Scenario::DeploymentFormation(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Fireteam")))
		== FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.Wedge")));
	TestTrue(TEXT("Zug mit Gruppen nebeneinander"), MilSim::Scenario::DeploymentFormation(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Platoon")))
		== FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));
	TestTrue(TEXT("Kompanie mit Unterverbaenden nebeneinander"), MilSim::Scenario::DeploymentFormation(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Company")))
		== FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));

	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		UMilMapInfo* Map = MakeTestMap();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		// Versorgung zuerst eingetragen - beim Aufstellen muss sie trotzdem hinter die Kampftruppe kommen
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_TeamLogistics"), 1, false), Force(TEXT("DA_Org_Platoon"), 1, false) };
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Squad"), 1, false) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::None;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const FMilOrganizationModel& Model = W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		// Platzierungsphase laeuft, Simulation steht
		TestTrue(TEXT("Platzierungsphase aktiv"), Scenario->IsPlacementPhase());
		TestEqual(TEXT("Spieltempo 0 (Simulation haelt an)"), Simulation->GetTimeScale(), 0.f);
		// Reihenfolge: Zug (Kampftruppe) steht vor dem Logistiktrupp (Front = +X im Raum der Seite 0)
		auto CentroidOf = [&](FMilOrgId Org)
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			FVector Centroid = FVector::ZeroVector;
			Store.ComputeCentroid(Units, Centroid);
			return Centroid;
		};
		if (TestEqual(TEXT("Blau: zwei Verbaende"), Scenario->GetSideOrgs(0).Num(), 2))
		{
			const FVector First = CentroidOf(Scenario->GetSideOrgs(0)[0]);
			const FVector Second = CentroidOf(Scenario->GetSideOrgs(0)[1]);
			TestTrue(FString::Printf(TEXT("Kampftruppe vor der Versorgung (%.0f vor %.0f)"), First.X, Second.X), First.X > Second.X);
		}
		// Versetzen: eigener Verband in den eigenen Raum, ausserhalb abgelehnt, fremder Verband abgelehnt
		const FMilOrgId Own = Scenario->GetSideOrgs(0)[0];
		const FVector Before = CentroidOf(Own);
		const FVector Target(-5000.f, 3000.f, 0.f);
		TestTrue(FString::Printf(TEXT("eigenen Verband versetzt (%s)"), *Error), Scenario->MoveForce(Own, Target, 0.f, &Error));
		const FVector After = CentroidOf(Own);
		TestTrue(FString::Printf(TEXT("steht am neuen Ort (%s -> %s)"), *Before.ToCompactString(), *After.ToCompactString()),
			FVector::Dist2D(After, Target) < 2000.f);
		TestFalse(TEXT("ausserhalb des eigenen Raums abgelehnt"), Scenario->MoveForce(Own, FVector(6000.f, 0.f, 0.f), 0.f, &Error));
		TestFalse(TEXT("fremder Verband abgelehnt"), Scenario->MoveForce(Scenario->GetSideOrgs(1)[0], Target, 0.f, &Error));
		// Zuordnung Einheit -> Verband der Aufstellung
		TArray<FMilUnitId> OwnUnits;
		Model.CollectUnitsRecursive(Own, OwnUnits);
		int32 Side = INDEX_NONE;
		TestTrue(TEXT("Einheit gehoert zum eigenen Verband"), Scenario->FindForceOf(OwnUnits[0], &Side) == Own && Side == 0);
		// Zuordnung Fahrzeug -> Verband: Die Auswahl kann nur aus Fahrzeugen bestehen (ein angeklickter Panzer ohne
		// abgesessene Besatzung). Fruehr stuerzte der Klick in der Aufstellungsphase dann ab (leere Einheitenliste).
		TArray<FMilVehicleId> AnyVehicles;
		FMilOrgId VehicleForce;
		for (int32 s = 0; s < 2 && !VehicleForce.IsValid(); ++s)
		{
			for (const FMilOrgId Org : Scenario->GetSideOrgs(s))
			{
				AnyVehicles.Reset();
				Model.CollectVehiclesRecursive(Org, AnyVehicles);
				if (!AnyVehicles.IsEmpty())
				{
					VehicleForce = Org;
					break;
				}
			}
		}
		if (TestTrue(TEXT("ein Verband mit Fahrzeug vorhanden"), VehicleForce.IsValid()))
		{
			int32 VehicleSide = INDEX_NONE;
			TestTrue(TEXT("Fahrzeug gehoert zu seinem Verband"),
				Scenario->FindForceOfVehicle(AnyVehicles[0], &VehicleSide) == VehicleForce && VehicleSide != INDEX_NONE);
		}
		TestFalse(TEXT("unbekanntes Fahrzeug gehoert zu keinem Verband"), Scenario->FindForceOfVehicle(FMilVehicleId()).IsValid());
		// Phase beenden: Simulation laeuft wieder
		Scenario->EndPlacementPhase();
		TestFalse(TEXT("Platzierungsphase beendet"), Scenario->IsPlacementPhase());
		TestEqual(TEXT("Spieltempo wieder 1"), Simulation->GetTimeScale(), 1.f);
		TestFalse(TEXT("nach der Phase kein Versetzen mehr"), Scenario->MoveForce(Own, Target, 0.f, &Error));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// ND-M7: Luftwaffe in der Aufstellung - Kampfflugzeuge fuellen den Luftvorrat (mehrere Vorraete je Seite) und
// werden nicht aufgestellt; Objektschutz steht wie jede Infanterie im Raum
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirForceScenarioTest, "MilSim.Game.Integration.AirForceScenario",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirForceScenarioTest::RunTest(const FString& Parameters)
{
	using namespace MilMenuTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		auto Real = [](const TCHAR* Name) { return FString::Printf(TEXT("/Game/MilSim/Data/Real/Organizations/%s.%s"), Name, Name); };
		UMilMapInfo* Map = MakeTestMap();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		FMilScenarioForce Eurofighter;
		Eurofighter.Template = Real(TEXT("DA_Org_DEU_EFStaffel"));
		FMilScenarioForce Tornado;
		Tornado.Template = Real(TEXT("DA_Org_DEU_TornEKRotte"));
		Tornado.Count = 2;
		FMilScenarioForce Guards;
		Guards.Template = Real(TEXT("DA_Org_DEU_ObjSchGrp"));
		Setup.Sides[0].Forces = { Eurofighter, Tornado, Guards };
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Squad"), 1) };
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		TestEqual(TEXT("nur der Objektschutz steht auf der Karte"), Scenario->GetSideOrgs(0).Num(), 1);
		const UMilAirSupportSubsystem* Air = W->GetSubsystem<UMilAirSupportSubsystem>();
		const FGameplayTag Blue = Setup.Sides[0].Faction;
		const TArray<const FMilAirSupportStock*> Stocks = Air->GetStocks(Blue);
		TestEqual(TEXT("zwei Luftvorraete (Eurofighter, Tornado)"), Stocks.Num(), 2);
		TestEqual(TEXT("Einsaetze: 12 Eurofighter + 2 x 2 Tornado"), Air->GetMissionsLeft(Blue), 16);
		const FMilAirSupportStock* Euro = Stocks.Num() == 2 ? Stocks[0] : nullptr;
		const FMilAirSupportStock* Torn = Stocks.Num() == 2 ? Stocks[1] : nullptr;
		if (TestNotNull(TEXT("Eurofighter-Vorrat"), Euro) && TestNotNull(TEXT("Tornado-Vorrat"), Torn))
		{
			TestTrue(TEXT("Eurofighter: Jagdschutz"), Euro->Kind == EMilAirMissionKind::AirPatrol && Euro->Missions == 12
				&& Euro->Aircraft.ToSoftObjectPath().GetAssetName() == TEXT("DA_Vehicle_DEU_Eurofighter"));
			TestTrue(TEXT("Tornado: Erdkampf mit Verweildauer"), Torn->Kind == EMilAirMissionKind::Strike && Torn->Missions == 4
				&& Torn->StationSeconds > 0.f && Torn->Aircraft.ToSoftObjectPath().GetAssetName() == TEXT("DA_Vehicle_DEU_TornadoIDS"));
		}
		TestTrue(TEXT("naechste Anforderung: erster Vorrat mit Einsaetzen"), Air->FindStock(Blue) == Euro);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
