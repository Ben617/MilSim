#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilControlMeasure.h"
#include "MilControlMeasureSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilOrgAI.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilTactics.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilCommandDelay.h"
#include "MilScenarioSettingsActor.h"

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

namespace MilCommandTest
{
	struct FContext
	{
		UWorld* World = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilOrganizationSubsystem* Orgs = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		FGameplayTag Blue;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!Units || Units->GetStore().Num() == 0)
			{
				return false;
			}
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			// vorhandene Einheiten der Testkarte weit weg
			FMilUnitStore& Store = Units->GetStoreMutable();
			for (int32 i = 0; i < Store.Num(); ++i)
			{
				Store.GetTransformsMutable()[i].Location = FVector(-300000.f - i * 300.f, 300000.f, 0.f);
				Store.GetPathsMutable()[i].Reset();
			}
			Store.CapturePreviousTransforms();
			return true;
		}

		FMilOrgId Spawn(const TCHAR* Name, const FVector& At)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name));
			const FMilOrgId Org = Template ? Orgs->SpawnFromTemplate(*Template, Blue, FTransform(At), 250.f) : FMilOrgId();
			Simulation->RunStepsImmediately(2);
			return Org;
		}

		TArray<FMilUnitId> UnitsOf(FMilOrgId Org) const
		{
			TArray<FMilUnitId> Result;
			Orgs->GetModel().CollectUnitsRecursive(Org, Result);
			return Result;
		}

		FVector CenterOf(FMilOrgId Org) const
		{
			FVector Center = FVector::ZeroVector;
			Units->GetStore().ComputeCentroid(UnitsOf(Org), Center);
			return Center;
		}

		bool Order(const FGameplayTag& Type, FMilOrgId Org, const FVector& Target)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = UnitsOf(Org);
			Request.TargetLocation = Target;
			return Commands->SubmitRequest(Request).IsAccepted();
		}

		void Wound(FMilOrgId Org, float Fraction)
		{
			TArray<FMilUnitId> Members = UnitsOf(Org);
			const int32 Count = FMath::CeilToInt(Members.Num() * Fraction);
			for (int32 k = 0; k < Count && k < Members.Num(); ++k)
			{
				Units->ApplyDamage(Members[k], 100000.f);
			}
		}
	};

	bool OpenMap(FAutomationTestBase& Test)
	{
		MilTest::SetCombatEnabled(false);
		MilTest::SetAIEnabled(false);
		return Test.TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	}
}

// D-M3: Bataillon greift ueber mehrere Ebenen an (zwei Kompanien vorn, Reserve folgt); Reserve uebernimmt bei Verlusten
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattalionMissionIntegrationTest, "MilSim.Game.Integration.BattalionMission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBattalionMissionIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCommandTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId Battalion = C.Spawn(TEXT("DA_Org_Battalion"), FVector(-8000.f, 0.f, 0.f));
		if (!TestTrue(TEXT("Bataillon"), Battalion.IsValid()))
		{
			return true;
		}
		const FVector Start = C.CenterOf(Battalion);
		TestTrue(TEXT("Angriff angenommen"), C.Order(MilSimTags::Command_Assault, Battalion, Start + FVector(14000.f, 0.f, 0.f)));
		C.Simulation->RunStepsImmediately(200);
		// Auftraege der Kompanien: zwei greifen an (eigene Befehlskette), eine folgt als Reserve
		const UMilOrderSubsystem* Orders = C.World->GetSubsystem<UMilOrderSubsystem>();
		auto TypeOf = [&](FMilOrgId Org) { const FMilOrder* O = Orders->FindOrder(C.Orgs->GetModel().FindOrg(Org)->CurrentCommand); return O ? O->Type : FGameplayTag(); };
		TArray<FMilOrgId> Attackers;
		FMilOrgId Reserve;
		for (const FMilOrgId Child : C.Orgs->GetModel().FindOrg(Battalion)->Children)
		{
			if (TypeOf(Child) == MilSimTags::Command_Assault) { Attackers.Add(Child); } else { Reserve = Child; }
		}
		TestEqual(TEXT("Zwei Kompanien greifen an"), Attackers.Num(), 2);
		if (!TestTrue(TEXT("Eine Kompanie in Reserve"), Reserve.IsValid() && TypeOf(Reserve) == MilSimTags::Command_Move) || Attackers.IsEmpty())
		{
			return true;
		}
		// Vordere Kompanie verliert 60 %: Reserve uebernimmt den Angriff
		const int32 ReplansBefore = C.Commands->NumReplans();
		const float ReserveX = static_cast<float>(C.CenterOf(Reserve).X);
		C.Wound(Attackers[0], 0.6f);
		C.Simulation->RunStepsImmediately(100);
		TestTrue(FString::Printf(TEXT("Neuplanung (%d)"), C.Commands->NumReplans() - ReplansBefore), C.Commands->NumReplans() > ReplansBefore);
		C.Simulation->RunStepsImmediately(800);
		TestTrue(FString::Printf(TEXT("Reserve greift an (%.0f m vor)"), (C.CenterOf(Reserve).X - ReserveX) / 100.f), C.CenterOf(Reserve).X > ReserveX + 800.f);
		return true;
	}));
	Finish();
	return true;
}

// D-M3: Verzoegern (Teil mit Verlusten weicht hinter die naechste Linie aus) und Bereitstellen im Verfuegungsraum
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDelayAssemblyIntegrationTest, "MilSim.Game.Integration.DelayAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDelayAssemblyIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCommandTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		// Verzoegern
		const FMilOrgId Company = C.Spawn(TEXT("DA_Org_Company"), FVector(-6000.f, -2000.f, 0.f));
		const FVector Start = C.CenterOf(Company);
		TestTrue(TEXT("Verzoegern angenommen"), C.Order(MilSimTags::Command_Delay, Company, Start + FVector(4000.f, 0.f, 0.f)));
		C.Simulation->RunStepsImmediately(600);
		TArray<TPair<float, FMilOrgId>> Platoons;
		for (const FMilOrgId Child : C.Orgs->GetModel().FindOrg(Company)->Children)
		{
			Platoons.Add({ static_cast<float>(C.CenterOf(Child).X), Child });
		}
		Platoons.Sort([](const TPair<float, FMilOrgId>& A, const TPair<float, FMilOrgId>& B) { return A.Key > B.Key; });
		const FMilOrgId Front = Platoons[0].Value;
		const float FrontX = Platoons[0].Key;
		const int32 ReplansBefore = C.Commands->NumReplans();
		C.Wound(Front, 0.3f);
		// 50 s statt 40 s: Seit die Verbaende am Ziel in die befohlene Blickrichtung einschwenken (S4-4),
		// braucht das Ausweichen etwas laenger - gemessen 29,9 m nach 40 s, geprueft werden 30 m.
		C.Simulation->RunStepsImmediately(1000);
		TestTrue(TEXT("Neuplanung: vordere Linie weicht aus"), C.Commands->NumReplans() > ReplansBefore);
		TestTrue(FString::Printf(TEXT("Vorderer Zug zurueckgegangen (%.1f m)"), (FrontX - C.CenterOf(Front).X) / 100.f), C.CenterOf(Front).X < FrontX - 3000.f);
		// Bereitstellen
		const FMilOrgId Second = C.Spawn(TEXT("DA_Org_Company"), FVector(-6000.f, 6000.f, 0.f));
		const FVector Area(3000.f, 6000.f, 0.f);
		TestTrue(TEXT("Bereitstellen angenommen"), C.Order(MilSimTags::Command_Assembly, Second, Area));
		C.Simulation->RunStepsImmediately(1600);
		int32 Inside = 0, Total = 0;
		for (const FMilUnitId U : C.UnitsOf(Second))
		{
			++Total;
			Inside += FVector::Dist2D(C.Units->GetStore().FindTransform(U)->Location, Area) < 10000.f ? 1 : 0; // Verfuegungsraum 100 m
		}
		TestTrue(FString::Printf(TEXT("Im Verfuegungsraum (%d von %d)"), Inside, Total), Inside >= Total * 0.8f);
		return true;
	}));
	Finish();
	return true;
}

// D-M4: Befehlsverzug ueber die Ebenen (Kern)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandDelayCoreTest, "MilSim.Core.CommandDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandDelayCoreTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Battalion = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Battalion"));
	const FGameplayTag Company = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Company"));
	const FGameplayTag Squad = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Squad"));
	TestEqual(TEXT("Kompanie 10 s"), MilSim::CommandDelay::PathSeconds({ Company }), 10.f, 0.01f);
	TestEqual(TEXT("Durchgriff Bataillon -> Kompanie -> Gruppe summiert"), MilSim::CommandDelay::PathSeconds({ Battalion, Company, Squad }), 40.f, 0.01f);
	TestEqual(TEXT("Ausfall Bataillon 3 min"), MilSim::CommandDelay::OutageSeconds(Battalion), 180.f, 0.01f);
	return true;
}

// D-M4: Befehlsverzug im Szenario und Ausfall des Gefechtsstands
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandDelayIntegrationTest, "MilSim.Game.Integration.CommandDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandDelayIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCommandTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		AMilScenarioSettingsActor* Scenario = C.World->SpawnActor<AMilScenarioSettingsActor>();
		Scenario->bCommandDelay = true;
		const FMilOrgId Company = C.Spawn(TEXT("DA_Org_Company"), FVector(-6000.f, 0.f, 0.f));
		auto Moving = [&]()
		{
			int32 N = 0;
			for (const FMilUnitId U : C.UnitsOf(Company)) { N += C.Units->GetStore().FindPath(U)->HasRemainingWaypoints() || C.Units->GetStoreMutable().FindMovementMutable(U)->Velocity.SizeSquared2D() > 100.f ? 1 : 0; }
			return N;
		};
		const FVector Start = C.CenterOf(Company);
		TestTrue(TEXT("Befehl angenommen"), C.Order(MilSimTags::Command_Move, Company, Start + FVector(4000.f, 0.f, 0.f)));
		C.Simulation->RunStepsImmediately(140);
		TestEqual(TEXT("Nach 7 s noch unterwegs (Kompanie 10 s)"), Moving(), 0);
		TestTrue(TEXT("Restverzug angezeigt"), C.Commands->GetPendingDelaySeconds(Company) > 0.f);
		C.Simulation->RunStepsImmediately(80);
		TestTrue(TEXT("Nach 11 s in Bewegung"), Moving() > 0);
		C.Simulation->RunStepsImmediately(600);
		// Kompaniefuehrer faellt: Gefechtsstand 60 s aus, Befehle zusaetzlich verzoegert
		const FMilUnitId Leader = C.Orgs->GetModel().FindOrg(Company)->Commander;
		C.Units->ApplyDamage(Leader, 100000.f);
		C.Simulation->RunStepsImmediately(40);
		TestTrue(TEXT("Gefechtsstand ausgefallen"), C.Commands->IsCommandPostOut(Company));
		TestTrue(TEXT("Zweiter Befehl angenommen"), C.Order(MilSimTags::Command_Move, Company, Start));
		const float BeforeX = static_cast<float>(C.CenterOf(Company).X);
		C.Simulation->RunStepsImmediately(600);
		TestTrue(FString::Printf(TEXT("Nach 30 s noch nicht zurueck (%.0f m)"), (BeforeX - C.CenterOf(Company).X) / 100.f), C.CenterOf(Company).X > BeforeX - 1000.f);
		C.Simulation->RunStepsImmediately(1500);
		TestTrue(FString::Printf(TEXT("Nach 105 s zurueckgegangen (%.0f m)"), (BeforeX - C.CenterOf(Company).X) / 100.f), C.CenterOf(Company).X < BeforeX - 1500.f);
		TestFalse(TEXT("Stellvertreter fuehrt"), C.Commands->IsCommandPostOut(Company));
		return true;
	}));
	Finish();
	return true;
}

// D-M5: Unterstellen (Panzerzug an Kompanie), Ebenenregel, Rueckfuehren; Kampfgruppe aus zwei Zuegen bilden und aufloesen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAttachIntegrationTest, "MilSim.Game.Integration.AttachTaskForce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAttachIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCommandTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId Company = C.Spawn(TEXT("DA_Org_Company"), FVector(-6000.f, 0.f, 0.f));
		const FMilOrgId Tanks = C.Spawn(TEXT("DA_Org_TankPlatoon"), FVector(-6000.f, -6000.f, 0.f));
		const FMilOrganizationModel& Model = C.Orgs->GetModel();
		auto Submit = [&](const FGameplayTag& Type, const TArray<FMilUnitId>& Units, FMilUnitId Target = FMilUnitId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = C.Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetUnit = Target;
			Request.TargetLocation = Target.IsValid() ? C.Units->GetStore().FindTransform(Target)->Location : FVector::ZeroVector;
			const bool bAccepted = C.Commands->SubmitRequest(Request).IsAccepted();
			C.Simulation->RunStepsImmediately(1);
			return bAccepted;
		};
		// Panzerzug an die Kompanie (Ziel: irgendein Soldat der Kompanie -> aufwaerts bis zur Kompanie)
		const FMilUnitId Rifleman = C.UnitsOf(Company).Last();
		TestTrue(TEXT("Unterstellen angenommen"), Submit(MilSimTags::Command_AttachOrg, C.UnitsOf(Tanks), Rifleman));
		TestEqual(TEXT("Panzerzug unter der Kompanie"), Model.FindOrg(Tanks)->Parent, Company);
		TestEqual(TEXT("Kompanie hat vier Zuege"), Model.FindOrg(Company)->Children.Num(), 4);
		TestTrue(TEXT("Herkunft gemerkt"), C.Orgs->IsAttached(Tanks));
		// Ebenenregel: Kompanie nicht unter einen Zug
		const FMilOrgId FirstPlatoon = Model.FindOrg(Company)->Children[0];
		TestFalse(TEXT("Kompanie nicht unter einem Zug"), C.Orgs->AttachOrg(Company, FirstPlatoon) == EMilOrgResult::Ok);
		// Rueckfuehren
		TestTrue(TEXT("Rueckfuehren angenommen"), Submit(MilSimTags::Command_RestoreOrg, C.UnitsOf(Tanks)));
		TestFalse(TEXT("Panzerzug wieder selbststaendig"), Model.FindOrg(Tanks)->Parent.IsValid());
		TestEqual(TEXT("Kompanie wieder drei Zuege"), Model.FindOrg(Company)->Children.Num(), 3);
		// Kampfgruppe aus zwei selbststaendigen Zuegen
		const FMilOrgId PlatoonA = C.Spawn(TEXT("DA_Org_Platoon"), FVector(3000.f, -4000.f, 0.f));
		TArray<FMilUnitId> Both = C.UnitsOf(PlatoonA);
		Both.Append(C.UnitsOf(Tanks));
		TestTrue(TEXT("Kampfgruppe angenommen"), Submit(MilSimTags::Command_FormTaskForce, Both));
		const FMilOrgId TaskForce = Model.FindOrg(PlatoonA)->Parent;
		if (!TestTrue(TEXT("Kampfgruppe gebildet"), TaskForce.IsValid() && C.Orgs->IsTaskForce(TaskForce)))
		{
			return true;
		}
		TestEqual(TEXT("Kampfgruppe mit zwei Zuegen"), Model.FindOrg(TaskForce)->Children.Num(), 2);
		TestEqual(TEXT("Kampfgruppe auf Kompanieebene"), Model.FindOrg(TaskForce)->Echelon, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Company")));
		// Auftrag an die Kampfgruppe laeuft als Befehlskette
		TestTrue(TEXT("Angriff der Kampfgruppe"), Submit(MilSimTags::Command_Assault, Both, FMilUnitId()));
		Submit(MilSimTags::Command_RestoreOrg, C.UnitsOf(PlatoonA));
		TestFalse(TEXT("Kampfgruppe aufgeloest"), Model.FindOrg(TaskForce) != nullptr);
		TestFalse(TEXT("Zug wieder selbststaendig"), Model.FindOrg(PlatoonA)->Parent.IsValid());
		return true;
	}));
	Finish();
	return true;
}

// D-M6: Meldung beim Ueberschreiten einer Phasenlinie, Verlustmeldung, Lagemeldung, taktische Zeichen (Ebene, Gattung)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReportIntegrationTest, "MilSim.Game.Integration.Reports",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReportIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCommandTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilReportSubsystem* Reports = C.World->GetSubsystem<UMilReportSubsystem>();
		UMilControlMeasureSubsystem* Measures = C.World->GetSubsystem<UMilControlMeasureSubsystem>();
		if (!TestNotNull(TEXT("Meldesystem"), Reports) || !TestNotNull(TEXT("Fuehrungsmittel"), Measures))
		{
			return true;
		}
		const FMilOrgId Platoon = C.Spawn(TEXT("DA_Org_Platoon"), FVector(-3000.f, 0.f, 0.f));
		const FMilOrgId Tanks = C.Spawn(TEXT("DA_Org_TankPlatoon"), FVector(-3000.f, -6000.f, 0.f));
		Measures->Add(EMilControlMeasureType::PhaseLine, C.Blue, { FVector2D(0.f, -4000.f), FVector2D(0.f, 4000.f) }, -1.f, TEXT("PL TEST"));
		auto Has = [&](const TCHAR* Text)
		{
			for (const FMilReport& Report : Reports->GetAll())
			{
				if (Report.Text.Contains(Text))
				{
					return true;
				}
			}
			return false;
		};
		C.Simulation->RunStepsImmediately(40);
		TestTrue(TEXT("Vorgehen angenommen"), C.Order(MilSimTags::Command_Move, Platoon, FVector(3000.f, 0.f, 0.f)));
		for (int32 k = 0; k < 60 && !Has(TEXT("erreicht PL TEST")); ++k)
		{
			C.Simulation->RunStepsImmediately(40);
		}
		TestTrue(TEXT("Meldung Phasenlinie erreicht"), Has(TEXT("erreicht PL TEST")));
		// Lagemeldung voll, dann Verluste
		const FMilSituation Full = Reports->GetSituation(Platoon);
		TestTrue(TEXT("Zug voll einsatzbereit"), Full.Total > 0 && Full.Strength > 0.99f && Full.Ammo > 0.9f);
		C.Wound(Platoon, 0.6f);
		C.Simulation->RunStepsImmediately(40);
		TestTrue(TEXT("Verlustmeldung"), Has(TEXT("Verluste")));
		const FMilSituation Hit = Reports->GetSituation(Platoon);
		TestTrue(TEXT("Staerke gesunken"), Hit.Strength < 0.5f && Hit.Active < Full.Active);
		// Zeichen: Zugebene enthaelt beide Zuege; Gattung Infanterie bzw. Panzer; Groessenzeichen
		TArray<FMilSymbol> Symbols;
		Reports->CollectSymbols(C.Blue, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Platoon")), Symbols);
		const FMilSymbol* Inf = Symbols.FindByPredicate([&](const FMilSymbol& S) { return S.Org == Platoon; });
		const FMilSymbol* Armor = Symbols.FindByPredicate([&](const FMilSymbol& S) { return S.Org == Tanks; });
		TestTrue(TEXT("Zeichen Infanteriezug"), Inf && Inf->Branch == EMilBranch::Infantry && Inf->Strength < 0.5f);
		TestTrue(TEXT("Zeichen Panzerzug"), Armor && Armor->Branch == EMilBranch::Armor);
		TestEqual(TEXT("Groessenzeichen Zug"), UMilReportSubsystem::EchelonMark(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Platoon"))), FString(TEXT("ooo")));
		// Fremde Sicht: ohne Aufklaerung keine Zeichen
		Reports->CollectSymbols(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red")), FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Platoon")), Symbols);
		TestFalse(TEXT("Gegner sieht nichts"), Symbols.ContainsByPredicate([&](const FMilSymbol& S) { return S.Org == Platoon || S.Org == Tanks; }));
		return true;
	}));
	Finish();
	return true;
}

// D-M7: Fuehrungs-KI - Entscheidung (Verzoegern, Angriff auf den Schwerpunkt, Szenarioziel, Verteidigen), Feindgruppen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandAICoreTest, "MilSim.Core.CommandAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandAICoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::OrgAI;
	FMilOrgAIParams Params;
	FMilCommandAIPerception P;
	P.InitialUnits = 100;
	P.ActiveUnits = 100;
	TestEqual(TEXT("Ohne Feind und Ziel verteidigen"), DecideCommand(P, Params).Mode, EMilCommandAIMode::Defend);
	P.bHasObjective = true;
	P.Objective = FVector(20000.f, 0.f, 0.f);
	const FMilCommandAIDecision ToObjective = DecideCommand(P, Params);
	TestTrue(TEXT("Angriff auf das Szenarioziel"), ToObjective.Mode == EMilCommandAIMode::Attack && ToObjective.Target.Equals(P.Objective));
	// Feindgruppen: 30 bei (10000, 0) und 5 bei (12000, 8000)
	TArray<FVector> Contacts;
	for (int32 k = 0; k < 30; ++k) { Contacts.Add(FVector(10000.f + k, 0.f, 0.f)); }
	for (int32 k = 0; k < 5; ++k) { Contacts.Add(FVector(12000.f, 8000.f + k, 0.f)); }
	GroupEnemies(Contacts, Params.ClusterSize, P.Enemies);
	TestEqual(TEXT("Zwei Feindgruppen"), P.Enemies.Num(), 2);
	const FMilCommandAIDecision Main = DecideCommand(P, Params);
	TestTrue(TEXT("Schwerpunkt auf der schwachen Gruppe"), Main.Mode == EMilCommandAIMode::Attack && FVector::Dist2D(Main.Target, FVector(12000.f, 8000.f, 0.f)) < 100.f);
	P.ActiveUnits = 60;
	TestEqual(TEXT("Unterlegen: verteidigen"), DecideCommand(P, Params).Mode, EMilCommandAIMode::Defend);
	P.ActiveUnits = 40;
	const FMilCommandAIDecision Delay = DecideCommand(P, Params);
	TestTrue(TEXT("Geschwaecht: verzoegern vom Feind weg"), Delay.Mode == EMilCommandAIMode::Delay && Delay.Target.X < 0.f);
	return true;
}

// D-M7: gegnerisches Bataillon erkennt einen Zug, greift mit zwei Kompanien an (Reserve folgt) und weicht nach Verlusten aus
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandAIIntegrationTest, "MilSim.Game.Integration.CommandAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandAIIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCommandTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		MilTest::SetAIEnabled(true);
		UMilOrgAISubsystem* AI = C.World->GetSubsystem<UMilOrgAISubsystem>();
		AI->GetParamsMutable().CommandInterval = 1.f;
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Battalion.DA_Org_Battalion"));
		const FMilOrgId Battalion = Template ? C.Orgs->SpawnFromTemplate(*Template, Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(6000.f, 0.f, 0.f)), 250.f) : FMilOrgId();
		const FMilOrgId Platoon = C.Spawn(TEXT("DA_Org_Platoon"), FVector(-2000.f, 0.f, 0.f));
		if (!TestTrue(TEXT("Verbaende"), Battalion.IsValid() && Platoon.IsValid()))
		{
			return true;
		}
		FMilCommandAIDecision State;
		for (int32 k = 0; k < 30 && !(AI->GetCommandState(Battalion, State) && State.Mode == EMilCommandAIMode::Attack); ++k)
		{
			C.Simulation->RunStepsImmediately(20);
		}
		TestEqual(TEXT("Bataillon greift an"), State.Mode, EMilCommandAIMode::Attack);
		TestTrue(TEXT("Ziel beim Zug"), FVector::Dist2D(State.Target, C.CenterOf(Platoon)) < 4000.f);
		C.Simulation->RunStepsImmediately(40);
		const UMilOrderSubsystem* Orders = C.World->GetSubsystem<UMilOrderSubsystem>();
		int32 Assaulting = 0;
		for (const FMilOrgId Child : C.Orgs->GetModel().FindOrg(Battalion)->Children)
		{
			const FMilOrder* O = Orders->FindOrder(C.Orgs->GetModel().FindOrg(Child)->CurrentCommand);
			Assaulting += O && O->Type == MilSimTags::Command_Assault ? 1 : 0;
		}
		TestEqual(TEXT("Zwei Kompanien greifen an, eine Reserve"), Assaulting, 2);
		// Verluste: Bataillon weicht aus
		C.Wound(Battalion, 0.6f);
		for (int32 k = 0; k < 30 && !(AI->GetCommandState(Battalion, State) && State.Mode == EMilCommandAIMode::Delay); ++k)
		{
			C.Simulation->RunStepsImmediately(20);
		}
		TestEqual(TEXT("Bataillon verzoegert"), State.Mode, EMilCommandAIMode::Delay);
		return true;
	}));
	Finish();
	return true;
}

// D-M8: Uebungskarte Kommandostrukturen - beide Bataillone, rotes Bataillon von der Fuehrungs-KI gefuehrt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandMapTest, "MilSim.Game.Integration.CommandMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandMapTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Command_Test"))))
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
		int32 Blue = 0, Red = 0;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			(Identity.Faction == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")) ? Blue : Red)++;
		}
		TestTrue(FString::Printf(TEXT("Beide Seiten in Bataillonsstaerke (%d/%d)"), Blue, Red), Blue > 200 && Red > 200);
		World->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(100);
		const UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilOrgAISubsystem* AI = World->GetSubsystem<UMilOrgAISubsystem>();
		int32 Led = 0;
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			FMilCommandAIDecision Decision;
			Led += AI->GetCommandState(Root, Decision) && Decision.Mode != EMilCommandAIMode::None ? 1 : 0;
		}
		TestEqual(TEXT("Rotes Bataillon von der Fuehrungs-KI gefuehrt"), Led, 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
