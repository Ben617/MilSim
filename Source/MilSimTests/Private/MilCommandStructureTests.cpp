#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilControlMeasure.h"
#include "MilControlMeasureSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilTactics.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel D Kommandostrukturen (D-M1 ff.)

// D-M1: Steuerungsmittel - Geometrie (Streifen, Kreis, Phasenlinie, Teilstreifen, Namen)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilControlMeasureCoreTest, "MilSim.Core.ControlMeasures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilControlMeasureCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ControlMeasures;
	FMilControlMeasure Lane;
	Lane.Type = EMilControlMeasureType::Boundary;
	Lane.Points = { FVector2D(0.f, 0.f), FVector2D(20000.f, 0.f) };
	Lane.Size = 10000.f;
	TestTrue(TEXT("Punkt im Streifen"), Contains(Lane, FVector2D(5000.f, 4000.f)));
	TestFalse(TEXT("Punkt neben dem Streifen"), Contains(Lane, FVector2D(5000.f, 6000.f)));
	TestFalse(TEXT("Punkt hinter dem Streifen"), Contains(Lane, FVector2D(-100.f, 0.f)));
	// Zwei Teilstreifen: links (Lane 0) bei -Y, rechts bei +Y (Achse nach +X; UE: Y rechts)
	const FVector2D Left = LanePoint(Lane, 1.f, 0, 2), Right = LanePoint(Lane, 1.f, 1, 2);
	TestTrue(TEXT("Teilstreifen am Ende, links und rechts"), Left.Equals(FVector2D(20000.f, -2500.f), 1.f) && Right.Equals(FVector2D(20000.f, 2500.f), 1.f));
	FMilControlMeasure Line;
	Line.Type = EMilControlMeasureType::PhaseLine;
	Line.Points = { FVector2D(10000.f, -5000.f), FVector2D(10000.f, 5000.f) };
	TestTrue(TEXT("Phasenlinie: Seiten verschieden"), SignedSide(Line, FVector2D(0.f, 0.f)) * SignedSide(Line, FVector2D(20000.f, 0.f)) < 0.f);
	TestEqual(TEXT("Abstand zur Phasenlinie"), Distance(Line, FVector2D(9000.f, 0.f)), 1000.f, 1.f);
	FMilControlMeasure Objective;
	Objective.Type = EMilControlMeasureType::Objective;
	Objective.Points = { FVector2D(0.f, 0.f) };
	Objective.Size = DefaultSize(EMilControlMeasureType::Objective);
	TestTrue(TEXT("Ziel enthaelt Mitte"), Contains(Objective, FVector2D(100.f, 100.f)));
	TArray<FVector2D> Outline;
	MilSim::ControlMeasures::Outline(Lane, Outline);
	TestEqual(TEXT("Streifen: geschlossenes Rechteck"), Outline.Num(), 5);
	TestEqual(TEXT("Namen der Phasenlinien"), DefaultName(EMilControlMeasureType::PhaseLine, 2), FString(TEXT("PL ROT")));
	TestEqual(TEXT("Zwei Punkte fuer Linien"), RequiredPoints(EMilControlMeasureType::PhaseLine), 2);
	return true;
}

// D-M1: Steuerungsmittel im PIE - anlegen, Darstellung (nur eigene Fraktion), Groesse aendern, naechstes finden, loeschen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilControlMeasureIntegrationTest, "MilSim.Game.Integration.ControlMeasures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilControlMeasureIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilControlMeasureSubsystem* Measures = World->GetSubsystem<UMilControlMeasureSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		auto CountActors = [World]() { int32 N = 0; for (TActorIterator<AMilControlMeasureActor> It(World); It; ++It) { ++N; } return N; };
		const int32 PL = Measures->Add(EMilControlMeasureType::PhaseLine, Blue, { FVector2D(5000.f, -5000.f), FVector2D(5000.f, 5000.f) });
		const int32 Lane = Measures->Add(EMilControlMeasureType::Boundary, Blue, { FVector2D(-5000.f, 0.f), FVector2D(10000.f, 0.f) });
		const int32 Objective = Measures->Add(EMilControlMeasureType::Objective, Blue, { FVector2D(9000.f, 0.f) });
		const int32 RedLine = Measures->Add(EMilControlMeasureType::PhaseLine, Red, { FVector2D(0.f, 0.f), FVector2D(0.f, 1000.f) });
		TestTrue(TEXT("Angelegt"), PL != 0 && Lane != 0 && Objective != 0 && RedLine != 0);
		TestEqual(TEXT("Name der ersten Phasenlinie"), Measures->Find(PL)->Name, FString(TEXT("PL BLAU")));
		TestEqual(TEXT("Darstellung nur der eigenen Planung"), CountActors(), 3);
		TestTrue(TEXT("Groesse aendern"), Measures->SetSize(Lane, 30000.f) && FMath::IsNearlyEqual(Measures->Find(Lane)->Size, 30000.f));
		TestEqual(TEXT("Naechstes: Phasenlinie"), Measures->FindNearest(FVector2D(5200.f, 1000.f), Blue, 1000.f, EMilControlMeasureType::PhaseLine), PL);
		TestEqual(TEXT("Rote Planung nicht fuer Blau"), Measures->FindNearest(FVector2D(0.f, 500.f), Blue, 500.f, EMilControlMeasureType::PhaseLine), 0);
		TestEqual(TEXT("Zu wenige Punkte abgelehnt"), Measures->Add(EMilControlMeasureType::PhaseLine, Blue, { FVector2D(0.f, 0.f) }), 0);
		TestTrue(TEXT("Loeschen"), Measures->Remove(PL) && !Measures->Find(PL));
		TestEqual(TEXT("Darstellung entfernt"), CountActors(), 2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// D-M2: Zerlegung mit Reserve und Streifen (Teilstreifen links -> rechts, Reserve hinten, nicht erforderlich)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMissionDecomposeTest, "MilSim.Core.Missions.Decompose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMissionDecomposeTest::RunTest(const FString& Parameters)
{
	TArray<FMilTacticalChild> Children;
	Children.Add({ FMilOrgId(1), FVector(0.f, -3000.f, 0.f), FGameplayTag() });
	Children.Add({ FMilOrgId(2), FVector(0.f, 0.f, 0.f), FGameplayTag() });
	Children.Add({ FMilOrgId(3), FVector(0.f, 3000.f, 0.f), FGameplayTag() });
	FMilDoctrineTask Maneuver;
	Maneuver.Role = EMilTaskRole::Maneuver;
	Maneuver.Count = 2;
	FMilDoctrineTask Reserve;
	Reserve.Role = EMilTaskRole::Reserve;
	Reserve.Count = -1;
	FMilTacticalLane Lane;
	Lane.bValid = true;
	Lane.Start = FVector2D(0.f, 0.f);
	Lane.End = FVector2D(50000.f, 0.f);
	Lane.Width = 20000.f;
	TArray<FMilTacticalTask> Tasks;
	MilSim::Tactics::Decompose(Children, FVector::ZeroVector, FVector(40000.f, 0.f, 0.f), { Maneuver, Reserve }, 6000.f, 15000.f, Lane, Tasks);
	if (!TestEqual(TEXT("Drei Teilauftraege"), Tasks.Num(), 3))
	{
		return true;
	}
	TestTrue(TEXT("Links vorn im linken Teilstreifen"), Tasks[0].TargetLocation.Equals(FVector(40000.f, -5000.f, 0.f), 1.f) && Tasks[0].Org == FMilOrgId(1));
	TestTrue(TEXT("Rechts vorn im rechten Teilstreifen"), Tasks[1].TargetLocation.Equals(FVector(40000.f, 5000.f, 0.f), 1.f));
	TestTrue(TEXT("Teilstreifen halb so breit"), Tasks[0].Lane.bValid && FMath::IsNearlyEqual(Tasks[0].Lane.Width, 10000.f));
	TestTrue(TEXT("Reserve hinten, nicht erforderlich"), Tasks[2].Role == EMilTaskRole::Reserve && !Tasks[2].bRequired
		&& FMath::IsNearlyEqual(static_cast<float>(Tasks[2].TargetLocation.X), 25000.f, 1.f));
	return true;
}

// D-M2: Kompanie greift in einem Streifen an - zwei Zuege vorn (je Teilstreifen), Reserve folgt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCompanyMissionIntegrationTest, "MilSim.Game.Integration.CompanyMission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCompanyMissionIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilControlMeasureSubsystem* Measures = World->GetSubsystem<UMilControlMeasureSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Company.DA_Org_Company"));
		if (!TestNotNull(TEXT("Kompanie"), Template))
		{
			return true;
		}
		const FMilOrgId Company = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FVector(-8000.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> CompanyUnits;
		Orgs->GetModel().CollectUnitsRecursive(Company, CompanyUnits);
		FVector Start;
		Store.ComputeCentroid(CompanyUnits, Start);
		Measures->Add(EMilControlMeasureType::Boundary, Blue, { FVector2D(Start), FVector2D(Start.X + 15000.f, Start.Y) }, 8000.f);
		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Assault;
		Request.Units = CompanyUnits;
		Request.TargetLocation = Start + FVector(12000.f, 0.f, 0.f);
		TestTrue(TEXT("Angriff angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(2400);
		TArray<TPair<float, FVector>> Platoons;
		for (const FMilOrgId Child : Orgs->GetModel().FindOrg(Company)->Children)
		{
			TArray<FMilUnitId> ChildUnits;
			Orgs->GetModel().CollectUnitsRecursive(Child, ChildUnits);
			FVector Center;
			Store.ComputeCentroid(ChildUnits, Center);
			Platoons.Add({ static_cast<float>(Center.X - Start.X), Center });
			AddInfo(FString::Printf(TEXT("Zug bei %s (vor %.0f m)"), *Center.ToCompactString(), (Center.X - Start.X) / 100.f));
		}
		if (!TestEqual(TEXT("Drei Zuege"), Platoons.Num(), 3))
		{
			return true;
		}
		Platoons.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key > B.Key; });
		TestTrue(TEXT("Zwei Zuege vorn"), Platoons[0].Key > 6000.f && Platoons[1].Key > 6000.f);
		TestTrue(TEXT("Vorn links und rechts"), (Platoons[0].Value.Y - Start.Y) * (Platoons[1].Value.Y - Start.Y) < 0.f);
		TestTrue(TEXT("Vorn im Streifen"), FMath::Abs(Platoons[0].Value.Y - Start.Y) < 4500.f && FMath::Abs(Platoons[1].Value.Y - Start.Y) < 4500.f);
		TestTrue(TEXT("Reserve hinten"), Platoons[2].Key < Platoons[1].Key - 3000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
