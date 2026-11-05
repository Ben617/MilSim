#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilControlMeasureSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilStrategy.h"
#include "MilStrategySubsystem.h"
#include "MilTacticalProfile.h"
#include "MilTestHelpers.h"
#include "Misc/Paths.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel ST, ST-M2/ST-M3/ST-M5: Die Strategie einer Seite wird im Spiel zum Plan - mit Fuehrungsmitteln,
// verteilten Verbaenden, einer Lagebeurteilung und Wechselregeln mit Hysterese.
namespace MilStrategyIntegrationTest
{
	FString OrgPath(const TCHAR* Name) { return FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name); }

	FMilScenarioForce Force(const TCHAR* Name, int32 Count)
	{
		FMilScenarioForce F;
		F.Template = OrgPath(Name);
		F.Count = Count;
		F.bMounted = false;
		return F;
	}

	// Testkarte L_Phase1_Test: Navmesh etwa +-100 m; Blau im Westen (Front nach Osten), Rot im Osten
	UMilMapInfo* MakeTestMap()
	{
		UMilMapInfo* Map = NewObject<UMilMapInfo>(GetTransientPackage(), NAME_None, RF_Transient);
		Map->DisplayName = FText::FromString(TEXT("Testkarte Strategie"));
		Map->MapPackage = TEXT("/Game/MilSim/Maps/L_Phase1_Test");
		FMilDeploymentZone& Blue = Map->Zones.AddDefaulted_GetRef();
		Blue.Name = TEXT("West"); Blue.Side = 0; Blue.Center = FVector2D(-6000.f, 0.f);
		Blue.HalfExtent = FVector2D(2500.f, 7000.f); Blue.FacingYaw = 0.f;
		FMilDeploymentZone& Red = Map->Zones.AddDefaulted_GetRef();
		Red.Name = TEXT("Ost"); Red.Side = 1; Red.Center = FVector2D(6000.f, 0.f);
		Red.HalfExtent = FVector2D(2500.f, 7000.f); Red.FacingYaw = 180.f;
		return Map;
	}

	// Strategie als Objekt (die Vorlagen im Inhalt legt create_strategy_content.py an; der Test bleibt
	// unabhaengig davon, damit er auch ohne die Assets laeuft)
	UMilStrategyDefinition* MakeStrategy(const TCHAR* Name, EMilStrategyRole Role, int32 Lanes, float MainFraction,
		EMilMainEffortSide Side, float Reserve)
	{
		UMilStrategyDefinition* S = NewObject<UMilStrategyDefinition>(GetTransientPackage(), Name, RF_Transient);
		S->DisplayName = FText::FromString(Name);
		S->Role = Role;
		S->Lanes = Lanes;
		S->MainEffortFraction = MainFraction;
		S->MainEffortSide = Side;
		S->ReserveFraction = Reserve;
		S->PhaseLines = Role == EMilStrategyRole::Attack ? 2 : 0;
		S->MinimumSeconds = 0.f;		// Hysterese im Test eigens geprueft
		S->StalledSeconds = 1.f;
		S->StalledLossFraction = 0.f;	// nur die Zeit entscheidet
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategyMeasuresTest, "MilSim.Game.Integration.StrategyPlan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStrategyMeasuresTest::RunTest(const FString& Parameters)
{
	using namespace MilStrategyIntegrationTest;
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
		// Blau greift an (vier Verbaende), Rot verteidigt
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_Platoon"), 3), Force(TEXT("DA_Org_TankPlatoon"), 1) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Attack;
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Platoon"), 2) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Options.bPlacementPhase = false;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		UMilStrategySubsystem* Strategy = W->GetSubsystem<UMilStrategySubsystem>();
		UMilControlMeasureSubsystem* Measures = W->GetSubsystem<UMilControlMeasureSubsystem>();
		if (!Strategy || !Measures)
		{
			AddError(TEXT("Strategie- oder Fuehrungsmittel-Subsystem fehlt"));
			return true;
		}

		// --- Rollen aus der Aufstellung ---
		TestTrue(TEXT("Blau ist Angreifer"), Strategy->RoleOf(0) == EMilStrategyRole::Attack);
		TestTrue(TEXT("Rot ist Verteidiger"), Strategy->RoleOf(1) == EMilStrategyRole::Defend);

		// Eine Abwehrstrategie fuer den Angreifer wird abgelehnt (Fehler in der Aufstellung, kein Plan)
		UMilStrategyDefinition* Wrong = MakeStrategy(TEXT("TestDefend"), EMilStrategyRole::Defend, 2, 0.5f,
			EMilMainEffortSide::Center, 0.2f);
		FString WrongError;
		TestFalse(TEXT("Abwehrstrategie fuer den Angreifer abgelehnt"),
			Strategy->SetStrategyDefinition(0, Wrong, &WrongError));
		TestTrue(TEXT("mit Begruendung"), !WrongError.IsEmpty());

		// --- ST-M2: Plan erzeugt Fuehrungsmittel ---
		UMilStrategyDefinition* Attack = MakeStrategy(TEXT("TestAttack"), EMilStrategyRole::Attack, 3, 0.6f,
			EMilMainEffortSide::Right, 0.2f);
		if (!TestTrue(FString::Printf(TEXT("Angriffsstrategie gesetzt (%s)"), *Error),
			Strategy->SetStrategyDefinition(0, Attack, &Error)))
		{
			return true;
		}
		const FMilStrategyPlan* Plan = Strategy->GetPlan(0);
		if (!Plan)
		{
			AddError(TEXT("kein Plan fuer Seite 0"));
			return true;
		}
		TestTrue(TEXT("Drei Streifen im Plan"), Plan->Lanes.Num() == 3);
		TestTrue(TEXT("Schwerpunkt rechts"), Plan->MainEffortLane == 2);
		// Fuehrungsmittel: drei Streifen + Ziel + zwei Phasenlinien + Reserveraum = 7
		const TArray<int32> AttackMeasures(Strategy->GetPlanMeasures(0));
		AddInfo(FString::Printf(TEXT("Plan Seite 0: %d Streifen, %d Fuehrungsmittel angelegt, %d Verbaende verteilt"),
			Plan->Lanes.Num(), AttackMeasures.Num(), Plan->Assignments.Num()));
		TestTrue(FString::Printf(TEXT("Sieben Fuehrungsmittel angelegt (%d)"), AttackMeasures.Num()), AttackMeasures.Num() == 7);

		// Arten und Fraktion stimmen
		int32 Boundaries = 0, Objectives = 0, PhaseLines = 0, Assemblies = 0;
		for (const int32 Id : Strategy->GetPlanMeasures(0))
		{
			const FMilControlMeasure* Measure = Measures->Find(Id);
			if (!Measure)
			{
				AddError(FString::Printf(TEXT("Fuehrungsmittel %d fehlt"), Id));
				continue;
			}
			TestTrue(TEXT("Fuehrungsmittel gehoert der Fraktion der Seite"), Measure->Faction == Setup.Sides[0].Faction);
			Boundaries += Measure->Type == EMilControlMeasureType::Boundary ? 1 : 0;
			Objectives += Measure->Type == EMilControlMeasureType::Objective ? 1 : 0;
			PhaseLines += Measure->Type == EMilControlMeasureType::PhaseLine ? 1 : 0;
			Assemblies += Measure->Type == EMilControlMeasureType::Assembly ? 1 : 0;
		}
		TestTrue(TEXT("Drei Streifen, ein Ziel, zwei Phasenlinien, ein Reserveraum"),
			Boundaries == 3 && Objectives == 1 && PhaseLines == 2 && Assemblies == 1);

		// Streifen liegen im eigenen Raum und das Ziel beim Gegner
		const FMilDeploymentZone* Own = Scenario->FindZone(0);
		const FMilDeploymentZone* Enemy = Scenario->FindZone(1);
		if (Own && Enemy)
		{
			for (const FMilStrategyLane& Lane : Plan->Lanes)
			{
				TestTrue(TEXT("Streifenanfang liegt im eigenen Raum (Breite)"),
					FMath::Abs(Lane.Start.Y - Own->Center.Y) <= Own->HalfExtent.Y + 1.f);
			}
			TestTrue(TEXT("Ziel ist der Raum des Gegners"), Plan->Objective.Equals(Enemy->Center, 1.f));
		}

		// --- ST-M1 im Spiel: Verbaende verteilt, der staerkste im Schwerpunkt ---
		TestTrue(TEXT("Alle vier Verbaende verteilt"), Plan->Assignments.Num() == 4);
		int32 Main = 0, Reserve = 0;
		for (const FMilStrategyAssignment& A : Plan->Assignments)
		{
			Main += A.Task == EMilStrategyTask::MainEffort ? 1 : 0;
			Reserve += A.Task == EMilStrategyTask::Reserve ? 1 : 0;
		}
		TestTrue(TEXT("Es gibt einen Hauptstoss"), Main >= 1);
		TestTrue(TEXT("TaskOf findet den Auftrag eines Verbandes"),
			Strategy->TaskOf(Plan->Assignments[0].Org) == Plan->Assignments[0].Task);
		TestTrue(TEXT("SideOf findet die Seite"), Strategy->SideOf(Plan->Assignments[0].Org) == 0);
		// Der Panzerzug hat den hoechsten Kampfwert (KA-M6) und steht damit im Schwerpunkt
		TestTrue(TEXT("Hauptstoss-Verband steht im Schwerpunktstreifen"),
			Strategy->LaneOf(Plan->Assignments[0].Org) == &Plan->Lanes[Plan->MainEffortLane]);

		// Neuer Plan ersetzt die alten Fuehrungsmittel (keine Haufen alter Streifen)
		UMilStrategyDefinition* Narrow = MakeStrategy(TEXT("TestNarrow"), EMilStrategyRole::Attack, 1, 1.f,
			EMilMainEffortSide::Center, 0.f);
		Strategy->SetStrategyDefinition(0, Narrow, &Error);
		const int32 AfterSwap = Strategy->GetPlanMeasures(0).Num();
		AddInfo(FString::Printf(TEXT("Nach dem Wechsel auf einen Streifen: %d Fuehrungsmittel"), AfterSwap));
		// ein Streifen + Ziel + zwei Phasenlinien, kein Reserveraum (ReserveFraction 0)
		TestTrue(FString::Printf(TEXT("Neuer Plan hat vier Fuehrungsmittel (%d)"), AfterSwap), AfterSwap == 4);
		int32 Stale = 0;
		for (const int32 Id : AttackMeasures)
		{
			Stale += Measures->Find(Id) != nullptr ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("Alle alten Fuehrungsmittel entfernt (%d uebrig)"), Stale), Stale == 0);

		// --- Verteidiger: Plan ohne Phasenlinien, Ziel ist die eigene Linie ---
		UMilStrategyDefinition* Defend = MakeStrategy(TEXT("TestDefend2"), EMilStrategyRole::Defend, 2, 0.5f,
			EMilMainEffortSide::Center, 0.25f);
		if (TestTrue(TEXT("Abwehrstrategie fuer den Verteidiger gesetzt"), Strategy->SetStrategyDefinition(1, Defend, &Error)))
		{
			const FMilStrategyPlan* RedPlan = Strategy->GetPlan(1);
			if (RedPlan && Enemy)
			{
				TestTrue(TEXT("Verteidiger ohne Phasenlinien"), RedPlan->PhaseLinePoints.IsEmpty());
				TestTrue(TEXT("Ziel des Verteidigers liegt im eigenen Raum, nicht beim Gegner"),
					FMath::Abs(RedPlan->Objective.X - Enemy->Center.X) < Enemy->HalfExtent.X + 1.f);
				TestTrue(TEXT("Verteidiger hat eigene Fuehrungsmittel"), Strategy->GetPlanMeasures(1).Num() >= 3);
			}
		}
		return true;
	}));
	// PIE beenden: der Test baut mit `BuildScenario` zusaetzliche Verbaende in die Welt. Ohne dieses Ende
	// laedt `AutomationOpenMap` die bereits offene Karte nicht neu, und der naechste Test findet eine
	// fremde Lage vor (so stuerzte MilSim.Game.Integration.Strength ab).
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

// ST-M5: Lagebeurteilung, Wechselregeln und Hysterese
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategyAdaptTest, "MilSim.Game.Integration.StrategyAdapt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStrategyAdaptTest::RunTest(const FString& Parameters)
{
	using namespace MilStrategyIntegrationTest;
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
		// Blau greift mit zwei Zuegen an, Rot verteidigt mit einem Bataillon: Blau ist deutlich unterlegen
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_Platoon"), 2) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Attack;
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_PzGrenKp"), 2) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Options.bPlacementPhase = false;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		UMilStrategySubsystem* Strategy = W->GetSubsystem<UMilStrategySubsystem>();
		if (!Strategy)
		{
			AddError(TEXT("Strategie-Subsystem fehlt"));
			return true;
		}

		// --- Lagebeurteilung ---
		UMilStrategyDefinition* Attack = MakeStrategy(TEXT("AdaptAttack"), EMilStrategyRole::Attack, 3, 0.6f,
			EMilMainEffortSide::Center, 0.2f);
		Attack->AbandonStrengthRatio = 0.f;		// zuerst ohne Aufgabe, damit die Beurteilung messbar bleibt
		Strategy->SetStrategyDefinition(0, Attack, &Error);
		const UMilStrategySubsystem::FAssessment A = Strategy->Assess(0);
		AddInfo(FString::Printf(TEXT("Lage Seite 0: eigener Kampfwert %.1f, gegnerischer %.1f, Verluste %.0f %%, Phase %d"),
			A.OwnValue, A.EnemyValue, 100.f * A.LossFraction, A.Phase));
		TestTrue(TEXT("Eigener Kampfwert ermittelt"), A.OwnValue > 0.f);
		TestTrue(TEXT("Gegnerischer Kampfwert ermittelt"), A.EnemyValue > 0.f);
		TestTrue(TEXT("Zwei Zuege gegen zwei Kompanien: unterlegen"), A.OwnValue < A.EnemyValue);
		TestTrue(TEXT("Am Anfang keine Verluste"), A.LossFraction < 0.05f);

		// --- Hysterese: vor MinimumSeconds wird nicht gewechselt ---
		UMilStrategyDefinition* Patient = MakeStrategy(TEXT("AdaptPatient"), EMilStrategyRole::Attack, 3, 0.6f,
			EMilMainEffortSide::Center, 0.2f);
		Patient->MinimumSeconds = 600.f;		// zehn Minuten Mindestlaufzeit
		Patient->AbandonStrengthRatio = 2.f;	// Bedingung waere sofort erfuellt
		Strategy->SetStrategyDefinition(0, Patient, &Error);
		const int32 ChangesBefore = Strategy->GetPlan(0)->Changes;
		for (int32 i = 0; i < 5; ++i)
		{
			Strategy->EvaluateStrategy(0);
		}
		TestTrue(TEXT("Hysterese: kein Wechsel vor der Mindestlaufzeit"), Strategy->GetPlan(0)->Changes == ChangesBefore);
		TestTrue(TEXT("Rolle bleibt Angriff"), Strategy->GetPlan(0)->Role == EMilStrategyRole::Attack);

		// --- Angriff aufgeben: unterlegen und Mindestlaufzeit um ---
		UMilStrategyDefinition* Doomed = MakeStrategy(TEXT("AdaptDoomed"), EMilStrategyRole::Attack, 3, 0.6f,
			EMilMainEffortSide::Center, 0.2f);
		Doomed->MinimumSeconds = 0.f;
		Doomed->AbandonStrengthRatio = 2.f;		// eigener Wert muss ueber dem Doppelten liegen - tut er nicht
		Strategy->SetStrategyDefinition(0, Doomed, &Error);
		Strategy->EvaluateStrategy(0);
		const FMilStrategyPlan* After = Strategy->GetPlan(0);
		TestTrue(TEXT("Unterlegener Angriff wird aufgegeben: Uebergang zur Verteidigung"),
			After->Role == EMilStrategyRole::Defend);
		TestTrue(TEXT("Der Wechsel ist gezaehlt"), After->Changes == 1);
		int32 StillMain = 0;
		for (const FMilStrategyAssignment& Assignment : After->Assignments)
		{
			StillMain += Assignment.Task == EMilStrategyTask::MainEffort ? 1 : 0;
		}
		TestTrue(TEXT("Nach dem Abbruch kein Hauptstoss mehr"), StillMain == 0);
		// Zweites Auswerten wechselt nicht erneut (kein Hin und Her)
		Strategy->EvaluateStrategy(0);
		TestTrue(TEXT("Kein zweiter Wechsel"), Strategy->GetPlan(0)->Changes == 1);

		// --- Schwerpunktverlagerung bei festgelaufenem Hauptstoss ---
		// Plan von Hand setzen, damit der Widerstand je Streifen eindeutig ist (ohne Gefahrenkarte waehlt
		// die Beurteilung den ersten Streifen mit der geringsten Bedrohung).
		FMilStrategyValues Values;
		Values.Role = EMilStrategyRole::Attack;
		Values.Lanes = 3;
		Values.MainEffortSide = EMilMainEffortSide::Left;
		Values.MinimumSeconds = 0.f;
		Values.StalledSeconds = 1.f;
		Values.StalledLossFraction = 0.f;
		Values.AbandonStrengthRatio = 0.f;		// Aufgabe aus, nur Verlagerung
		FMilStrategyArea Area;
		Area.Center = FVector2D(-6000.f, 0.f);
		Area.HalfExtent = FVector2D(2500.f, 7000.f);
		FMilStrategyPlan Manual = MilSim::Strategy::MakePlan(Values, Area, FVector2D(6000.f, 0.f));
		TArray<FMilOrgId> Orgs = Scenario->GetSideOrgs(0);
		TArray<float> Strengths;
		Strengths.Init(10.f, Orgs.Num());
		MilSim::Strategy::AssignOrgs(Manual, Orgs, Strengths);
		Manual.Seconds = 60.f;					// Mindestlaufzeit vorbei
		// 120 s ohne Phasenfortschritt: der Hauptstoss ist festgelaufen (StalledSeconds 1 s)
		Strategy->SetPlanForTest(0, Manual, 120.f);
		const int32 MainBefore = Strategy->GetPlan(0)->MainEffortLane;
		TestTrue(TEXT("Schwerpunkt beginnt links"), MainBefore == 0);

		// Ohne erkannten Widerstand ist der Schwerpunktstreifen schon der schwaechste: kein Wechsel.
		Strategy->EvaluateStrategy(0);
		TestTrue(TEXT("Ohne erkannten Widerstand kein Wechsel"), Strategy->GetPlan(0)->Changes == 0);

		// Jetzt starker Widerstand im linken Streifen (Gefahrenkarte, KA-M4): entlang seiner Achse eintragen,
		// genau an den Stellen, an denen die Lagebeurteilung abtastet.
		UMilCoverSubsystem* Cover = W->GetSubsystem<UMilCoverSubsystem>();
		if (!Cover)
		{
			AddError(TEXT("Deckungssubsystem fehlt"));
			return true;
		}
		const FMilStrategyLane& Left = Strategy->GetPlan(0)->Lanes[0];
		for (int32 s = 1; s <= 4; ++s)
		{
			const FVector2D At = FMath::Lerp(Left.Start, Left.End, s / 5.f);
			Cover->AddThreatForTest(Setup.Sides[0].Faction, FVector(At.X, At.Y, 0.f), 50.f);
		}
		Strategy->EvaluateStrategy(0);
		const FMilStrategyPlan* Shifted = Strategy->GetPlan(0);
		AddInfo(FString::Printf(TEXT("Festgelaufen: Schwerpunkt von Streifen %d auf %d, %d Wechsel"),
			MainBefore, Shifted->MainEffortLane, Shifted->Changes));
		TestTrue(TEXT("Verlagerung aus dem Streifen mit dem Widerstand heraus"), Shifted->MainEffortLane != MainBefore);
		TestTrue(TEXT("Der Wechsel ist gezaehlt"), Shifted->Changes == 1);
		TestTrue(TEXT("Der neue Schwerpunkt traegt den Auftrag"),
			Shifted->Lanes[Shifted->MainEffortLane].Task == EMilStrategyTask::MainEffort);
		TestTrue(TEXT("Der alte Streifen fesselt jetzt"),
			Shifted->Lanes[MainBefore].Task == EMilStrategyTask::Fixing);
		// Keine untaetige Reserve: wer zurueckgehalten war, steht jetzt im neuen Schwerpunkt
		TestFalse(TEXT("Nach der Verlagerung keine Reserve ohne Streifen"),
			Shifted->Assignments.ContainsByPredicate([](const FMilStrategyAssignment& X)
				{ return X.Task == EMilStrategyTask::Reserve && X.Lane == INDEX_NONE; }));
		// Kein Hin und Her: der neue Schwerpunkt ist der schwaechste Streifen, also wird nicht zurueckgewechselt
		Strategy->EvaluateStrategy(0);
		TestTrue(TEXT("Kein Wechsel zurueck in den Streifen mit dem Widerstand"), Strategy->GetPlan(0)->Changes == 1);
		return true;
	}));
	// PIE beenden: der Test baut mit `BuildScenario` zusaetzliche Verbaende in die Welt. Ohne dieses Ende
	// laedt `AutomationOpenMap` die bereits offene Karte nicht neu, und der naechste Test findet eine
	// fremde Lage vor (so stuerzte MilSim.Game.Integration.Strength ab).
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

// ST-M3: Wahl der KI - gewichtet nach Lage, reproduzierbar, Rolle passend
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategyChoiceTest, "MilSim.Game.Integration.StrategyChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStrategyChoiceTest::RunTest(const FString& Parameters)
{
	using namespace MilStrategyIntegrationTest;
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
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_Platoon"), 2) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Attack;
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Platoon"), 2) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Options.bPlacementPhase = false;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		UMilStrategySubsystem* Strategy = W->GetSubsystem<UMilStrategySubsystem>();

		// Strategien in die Einstellungen legen (im Spiel kommen sie aus dem Inhalt)
		UMilSimSettings* Settings = GetMutableDefault<UMilSimSettings>();
		const TArray<TSoftObjectPtr<UMilStrategyDefinition>> Saved = Settings->Strategies;
		UMilStrategyDefinition* Broad = MakeStrategy(TEXT("ChoiceBroad"), EMilStrategyRole::Attack, 3, 0.5f,
			EMilMainEffortSide::Center, 0.1f);
		UMilStrategyDefinition* Flank = MakeStrategy(TEXT("ChoiceFlank"), EMilStrategyRole::Attack, 2, 0.7f,
			EMilMainEffortSide::Right, 0.2f);
		Flank->EnvelopmentFraction = 0.8f;
		UMilStrategyDefinition* Front = MakeStrategy(TEXT("ChoiceFront"), EMilStrategyRole::Defend, 2, 0.6f,
			EMilMainEffortSide::Center, 0.1f);
		UMilStrategyDefinition* Deep = MakeStrategy(TEXT("ChoiceDeep"), EMilStrategyRole::Defend, 2, 0.5f,
			EMilMainEffortSide::Center, 0.3f);
		Deep->Echelons = 2;
		Settings->Strategies = { Broad, Flank, Front, Deep };

		// Nur Strategien der passenden Rolle stehen zur Wahl
		TestTrue(TEXT("Zwei Angriffsstrategien verfuegbar"),
			Strategy->GetAvailable(EMilStrategyRole::Attack).Num() == 2);
		TestTrue(TEXT("Zwei Abwehrstrategien verfuegbar"),
			Strategy->GetAvailable(EMilStrategyRole::Defend).Num() == 2);
		TestTrue(TEXT("Alle vier ohne Filter"), Strategy->GetAvailable().Num() == 4);

		// Die KI waehlt eine Strategie ihrer Rolle - und bei gleichem Startwert dieselbe (reproduzierbar)
		const UMilStrategyDefinition* First = Strategy->ChooseForAI(1, 1234);
		const UMilStrategyDefinition* Again = Strategy->ChooseForAI(1, 1234);
		if (!First)
		{
			AddError(TEXT("KI hat keine Strategie gewaehlt"));
			Settings->Strategies = Saved;
			return true;
		}
		AddInfo(FString::Printf(TEXT("KI-Wahl Seite 1 (Verteidiger): %s"), *First->GetName()));
		TestTrue(TEXT("KI waehlt eine Abwehrstrategie"), First->Role == EMilStrategyRole::Defend);
		TestTrue(TEXT("Gleicher Startwert, gleiche Wahl"), First == Again);
		TestTrue(TEXT("KI-Wahl fuer den Angreifer ist eine Angriffsstrategie"),
			Strategy->ChooseForAI(0, 99)->Role == EMilStrategyRole::Attack);

		// Wahl setzen baut den Plan auf
		TestTrue(TEXT("KI-Wahl gesetzt"), Strategy->ChooseAndSetForAI(1, 1234));
		const FMilStrategyPlan* Plan = Strategy->GetPlan(1);
		TestTrue(TEXT("Plan der KI-Seite steht"), Plan != nullptr && Plan->IsValid());
		if (Plan)
		{
			TestTrue(TEXT("Plan traegt die gewaehlte Strategie"), Plan->Strategy.Contains(First->GetName()));
		}

		// Ohne Strategien in den Einstellungen waehlt die KI nichts (statt zu raten)
		Settings->Strategies.Reset();
		TestTrue(TEXT("Ohne Vorlagen keine Wahl"), Strategy->ChooseForAI(1, 1) == nullptr);
		Settings->Strategies = Saved;
		return true;
	}));
	// PIE beenden: der Test baut mit `BuildScenario` zusaetzliche Verbaende in die Welt. Ohne dieses Ende
	// laedt `AutomationOpenMap` die bereits offene Karte nicht neu, und der naechste Test findet eine
	// fremde Lage vor (so stuerzte MilSim.Game.Integration.Strength ab).
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

// ST-M3/ST-M4: Die Aufstellung bringt die Strategien mit, der Angreifer waehlt zuerst; die Vorlagen des
// Projekts stehen zur Wahl; der Plan rueckt mit den Phasenlinien vor und gibt die Reserve frei.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategySetupTest, "MilSim.Game.Integration.StrategySetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStrategySetupTest::RunTest(const FString& Parameters)
{
	using namespace MilStrategyIntegrationTest;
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
		// --- Die Vorlagen des Projekts sind eingetragen (Config, ST-M1) ---
		UMilStrategySubsystem* Strategy = W->GetSubsystem<UMilStrategySubsystem>();
		if (!Strategy)
		{
			AddError(TEXT("Strategie-Subsystem fehlt"));
			return true;
		}
		const TArray<const UMilStrategyDefinition*> Attacks = Strategy->GetAvailable(EMilStrategyRole::Attack);
		const TArray<const UMilStrategyDefinition*> Defences = Strategy->GetAvailable(EMilStrategyRole::Defend);
		FString Names;
		for (const UMilStrategyDefinition* Definition : Attacks)
		{
			Names += (Names.IsEmpty() ? TEXT("") : TEXT(", ")) + Definition->DisplayName.ToString();
		}
		for (const UMilStrategyDefinition* Definition : Defences)
		{
			Names += TEXT(", ") + Definition->DisplayName.ToString();
		}
		AddInfo(FString::Printf(TEXT("Strategien des Projekts: %d Angriff, %d Verteidigung (%s)"),
			Attacks.Num(), Defences.Num(), *Names));
		TestTrue(TEXT("Drei Angriffsstrategien im Projekt"), Attacks.Num() == 3);
		TestTrue(TEXT("Drei Abwehrstrategien im Projekt"), Defences.Num() == 3);

		// --- Aufstellung mit eigener Wahl fuer Blau, KI-Wahl fuer Rot ---
		UMilMapInfo* Map = MakeTestMap();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_Platoon"), 2), Force(TEXT("DA_Org_TankPlatoon"), 1) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Attack;
		Setup.Sides[0].Strategy = TEXT("/Game/MilSim/Data/Strategies/DA_Strategy_Envelopment.DA_Strategy_Envelopment");
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Platoon"), 2) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Sides[1].Strategy.Reset();	// die KI waehlt
		Setup.Options.bPlacementPhase = false;
		Setup.World.Seed = 4242;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		// Die Rolle steht an einer Stelle fuer Menue und Subsystem
		TestTrue(TEXT("Rolle aus der Aufstellung: Blau greift an"),
			MilSim::Scenario::StrategyRole(Setup, 0) == EMilStrategyRole::Attack
			&& Strategy->RoleOf(0) == EMilStrategyRole::Attack);

		Strategy->SetupFromScenario(true);
		const FMilStrategyPlan* Blue = Strategy->GetPlan(0);
		const FMilStrategyPlan* Red = Strategy->GetPlan(1);
		if (!Blue || !Red)
		{
			AddError(TEXT("nicht beide Seiten haben einen Plan"));
			return true;
		}
		AddInfo(FString::Printf(TEXT("Aufstellung: Blau '%s' (%d Streifen), Rot '%s' (%d Streifen)"),
			*FPaths::GetBaseFilename(Blue->Strategy), Blue->Lanes.Num(),
			*FPaths::GetBaseFilename(Red->Strategy), Red->Lanes.Num()));
		TestTrue(TEXT("Blau hat die gewaehlte Strategie (Umfassung)"), Blue->Strategy.Contains(TEXT("Envelopment")));
		TestTrue(TEXT("Blau greift an"), Blue->Role == EMilStrategyRole::Attack);
		TestTrue(TEXT("Umfassung: der Hauptstoss hat einen Zwischenpunkt"),
			Blue->FindMainEffort() != nullptr && Blue->FindMainEffort()->bHasWaypoint);
		TestTrue(TEXT("Rot hat eine Abwehrstrategie (von der KI gewaehlt)"), Red->Role == EMilStrategyRole::Defend);
		TestTrue(TEXT("Rot hat eine der Vorlagen des Projekts"), Red->Strategy.Contains(TEXT("DA_Strategy_")));

		// Reproduzierbar: dieselbe Aufstellung, dieselbe Wahl der KI
		const FString RedChoice = Red->Strategy;
		Strategy->SetupFromScenario(true);
		TestTrue(TEXT("Dieselbe Aufstellung ergibt dieselbe KI-Wahl"), Strategy->GetPlan(1)->Strategy == RedChoice);

		// Das taktische Profil der Strategie liegt an den Verbaenden (UT-M1)
		const UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilStrategyPlan* Current = Strategy->GetPlan(0);
		if (Orgs && Current && !Current->Assignments.IsEmpty())
		{
			const UMilTacticalProfile* Profile = Orgs->GetEffectiveProfile(Current->Assignments[0].Org);
			TestTrue(TEXT("Verband hat ein taktisches Profil aus der Strategie"), Profile != nullptr);
			if (Profile)
			{
				AddInfo(FString::Printf(TEXT("Profil des ersten Verbandes: %s"), *Profile->DisplayName.ToString()));
			}
		}

		// --- ST-M4: Phasenfortschritt ---
		// Plan von Hand mit einer Phasenlinie dicht vor dem Verband, damit der Fortschritt messbar ist.
		FMilStrategyValues Values;
		Values.Role = EMilStrategyRole::Attack;
		Values.Lanes = 1;
		Values.PhaseLines = 1;
		Values.ReserveFraction = 0.5f;	// genug Verbaende fuer eine Reserve
		FMilStrategyArea Area;
		Area.Center = FVector2D(-6000.f, 0.f);
		Area.HalfExtent = FVector2D(2500.f, 7000.f);
		FMilStrategyPlan Phase = MilSim::Strategy::MakePlan(Values, Area, FVector2D(6000.f, 0.f));
		TArray<FMilOrgId> Orgs0 = Scenario->GetSideOrgs(0);
		TArray<float> Strengths;
		for (int32 i = 0; i < Orgs0.Num(); ++i)
		{
			Strengths.Add(100.f - i);
		}
		MilSim::Strategy::AssignOrgs(Phase, Orgs0, Strengths);
		TestTrue(TEXT("Eine Phasenlinie im Plan"), Phase.PhaseLinePoints.Num() == 2);
		const int32 ReserveCount = Phase.Assignments.FilterByPredicate(
			[](const FMilStrategyAssignment& A) { return A.Task == EMilStrategyTask::Reserve; }).Num();
		AddInfo(FString::Printf(TEXT("Phasenplan: %d Verbaende, davon %d Reserve"), Phase.Assignments.Num(), ReserveCount));

		// Die Phasenlinie liegt vor dem Verband: noch nicht erreicht
		Strategy->SetPlanForTest(0, Phase);
		Strategy->UpdatePhase(0);
		TestTrue(TEXT("Phasenlinie noch nicht erreicht"), Strategy->GetPlan(0)->Phase == 0);

		// Jetzt die Linie hinter den Verband legen (so, als haette er sie ueberschritten)
		FMilStrategyPlan Reached = Phase;
		Reached.PhaseLinePoints[0] = FVector2D(-20000.f, -7000.f);
		Reached.PhaseLinePoints[1] = FVector2D(-20000.f, 7000.f);
		Strategy->SetPlanForTest(0, Reached, 99.f);
		Strategy->UpdatePhase(0);
		const FMilStrategyPlan* After = Strategy->GetPlan(0);
		TestTrue(TEXT("Phase erreicht"), After->Phase == 1);
		if (ReserveCount > 0)
		{
			TestFalse(TEXT("Reserve ist frei (keine zurueckgehaltenen Verbaende mehr)"),
				After->Assignments.ContainsByPredicate([](const FMilStrategyAssignment& A)
					{ return A.Task == EMilStrategyTask::Reserve; }));
		}
		// Keine zweite Phase (es gab nur eine Linie)
		Strategy->UpdatePhase(0);
		TestTrue(TEXT("Keine weitere Phase ohne weitere Linie"), Strategy->GetPlan(0)->Phase == 1);
		return true;
	}));
	// PIE beenden: der Test baut mit `BuildScenario` zusaetzliche Verbaende in die Welt. Ohne dieses Ende
	// laedt `AutomationOpenMap` die bereits offene Karte nicht neu, und der naechste Test findet eine
	// fremde Lage vor (so stuerzte MilSim.Game.Integration.Strength ab).
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
