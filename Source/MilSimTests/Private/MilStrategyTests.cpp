#include "Misc/AutomationTest.h"
#include "MilStrategy.h"
#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel ST, ST-M1/ST-M2: Die Strategie einer Seite wird zum Plan - Streifen, Ziel, Phasenlinien,
// Reserveraum, Rollen der Verbaende. Vorher begann ein Gefecht ohne Absicht: Jede Seite hatte hoechstens
// "angreifen" oder "verteidigen", und ab dem Start entschied jeder Verband fuer sich.
namespace MilStrategyTest
{
	// Eigener Raum: 1 km x 1 km, Front nach Osten (+X), Mitte im Ursprung
	FMilStrategyArea OwnArea()
	{
		FMilStrategyArea A;
		A.Center = FVector2D::ZeroVector;
		A.HalfExtent = FVector2D(50000.f, 50000.f);
		A.FacingYaw = 0.f;
		return A;
	}

	const FVector2D EnemyCenter(300000.f, 0.f);	// 3 km voraus

	FMilStrategyValues Frontal()
	{
		FMilStrategyValues V;
		V.Role = EMilStrategyRole::Attack;
		V.Lanes = 3;
		V.MainEffortFraction = 0.6f;
		V.MainEffortSide = EMilMainEffortSide::Center;
		V.ReserveFraction = 0.2f;
		V.PhaseLines = 2;
		V.bPreparationFire = true;
		return V;
	}

	FMilStrategyValues Envelopment()
	{
		FMilStrategyValues V = Frontal();
		V.MainEffortSide = EMilMainEffortSide::Right;
		V.EnvelopmentFraction = 0.8f;
		V.MainEffortFraction = 0.7f;
		return V;
	}

	FMilStrategyValues InDepth()
	{
		FMilStrategyValues V;
		V.Role = EMilStrategyRole::Defend;
		V.Lanes = 2;
		V.Echelons = 2;
		V.MainEffortFraction = 0.5f;
		V.ReserveFraction = 0.15f;
		V.ScreenFraction = 0.15f;
		V.PhaseLines = 0;
		return V;
	}

	FMilOrgId Org(uint32 Value) { return FMilOrgId(Value); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategyPlanTest, "MilSim.Core.Strategy.Plan",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilStrategyPlanTest::RunTest(const FString& Parameters)
{
	using namespace MilStrategyTest;

	// --- Frontalstoss mit Schwerpunkt in der Mitte ---
	const FMilStrategyPlan Plan = MilSim::Strategy::MakePlan(Frontal(), OwnArea(), EnemyCenter);
	TestTrue(TEXT("Plan hat drei Streifen"), Plan.Lanes.Num() == 3);
	TestTrue(TEXT("Schwerpunkt ist der mittlere Streifen"), Plan.MainEffortLane == 1);
	const FMilStrategyLane* Main = Plan.FindMainEffort();
	if (!Main)
	{
		AddError(TEXT("kein Hauptstoss im Plan"));
		return false;
	}
	TestTrue(TEXT("Ziel ist der Raum des Gegners"), Plan.Objective.Equals(EnemyCenter, 1.f));
	TestTrue(TEXT("Hauptstoss zielt nach vorn (Richtung Gegner)"), Main->End.X > Main->Start.X);
	TestTrue(TEXT("Hauptstoss hat den groessten Kraefteanteil"),
		Main->ForceFraction > Plan.Lanes[0].ForceFraction && Main->ForceFraction > Plan.Lanes[2].ForceFraction);

	// Anteile: Streifen plus Reserve ergeben 1
	float Sum = 0.f;
	for (const FMilStrategyLane& Lane : Plan.Lanes)
	{
		Sum += Lane.ForceFraction;
	}
	AddInfo(FString::Printf(TEXT("Frontalstoss: Anteile %.2f / %.2f / %.2f, Reserve %.2f"),
		Plan.Lanes[0].ForceFraction, Plan.Lanes[1].ForceFraction, Plan.Lanes[2].ForceFraction, Plan.Values.ReserveFraction));
	TestTrue(FString::Printf(TEXT("Streifen + Reserve = 1 (%.3f + %.2f)"), Sum, Plan.Values.ReserveFraction),
		FMath::IsNearlyEqual(Sum + Plan.Values.ReserveFraction, 1.f, 0.01f));

	// Streifen liegen nebeneinander und ueberlappen nicht: drei Streifen auf 1 km = je 333 m
	TestTrue(FString::Printf(TEXT("Streifenbreite 1/3 des Raumes (%.0f cm)"), Main->Width),
		FMath::IsNearlyEqual(Main->Width, 100000.f / 3.f, 10.f));
	const float Gap = FMath::Abs(Plan.Lanes[1].Start.Y - Plan.Lanes[0].Start.Y);
	TestTrue(FString::Printf(TEXT("Abstand der Achsen = Streifenbreite (%.0f cm)"), Gap),
		FMath::IsNearlyEqual(Gap, Main->Width, 10.f));
	// Alle Achsen liegen innerhalb des eigenen Raumes (Breite +/- 500 m)
	for (const FMilStrategyLane& Lane : Plan.Lanes)
	{
		TestTrue(TEXT("Achsenanfang liegt im eigenen Raum"), FMath::Abs(Lane.Start.Y) <= 50000.f);
	}

	// Phasenlinien: zwei Linien zwischen vorderem Rand und Ziel, quer zur Richtung
	TestTrue(TEXT("Zwei Phasenlinien (vier Punkte)"), Plan.PhaseLinePoints.Num() == 4);
	if (Plan.PhaseLinePoints.Num() == 4)
	{
		TestTrue(TEXT("Erste Phasenlinie liegt vor der zweiten"), Plan.PhaseLinePoints[0].X < Plan.PhaseLinePoints[2].X);
		TestTrue(TEXT("Phasenlinie liegt zwischen eigenem Rand und Ziel"),
			Plan.PhaseLinePoints[0].X > 50000.f && Plan.PhaseLinePoints[2].X < EnemyCenter.X);
		TestTrue(TEXT("Phasenlinie liegt quer zur Richtung"),
			FMath::IsNearlyEqual(Plan.PhaseLinePoints[0].X, Plan.PhaseLinePoints[1].X, 1.f)
			&& Plan.PhaseLinePoints[0].Y < Plan.PhaseLinePoints[1].Y);
	}
	// Reserveraum liegt hinter dem eigenen Raum
	TestTrue(TEXT("Reserveraum liegt hinten"), Plan.ReserveArea.X < 0.f);

	// --- Umfassung: Hauptstoss weicht seitlich aus ---
	const FMilStrategyPlan Envelop = MilSim::Strategy::MakePlan(Envelopment(), OwnArea(), EnemyCenter);
	const FMilStrategyLane* EnvelopMain = Envelop.FindMainEffort();
	if (!EnvelopMain)
	{
		AddError(TEXT("kein Hauptstoss bei der Umfassung"));
		return false;
	}
	TestTrue(TEXT("Umfassung: Schwerpunkt auf der rechten Flanke"), Envelop.MainEffortLane == 2);
	TestTrue(TEXT("Umfassung: Zwischenpunkt gesetzt"), EnvelopMain->bHasWaypoint);
	AddInfo(FString::Printf(TEXT("Umfassung: Achse %s -> %s ueber %s"),
		*EnvelopMain->Start.ToString(), *EnvelopMain->End.ToString(), *EnvelopMain->Waypoint.ToString()));
	TestTrue(TEXT("Umfassung: Zwischenpunkt liegt seitlich ausserhalb des Streifens"),
		FMath::Abs(EnvelopMain->Waypoint.Y) > FMath::Abs(EnvelopMain->Start.Y) + 0.5f * EnvelopMain->Width);
	TestTrue(TEXT("Umfassung: Zwischenpunkt liegt vor dem Ausgangsraum"), EnvelopMain->Waypoint.X > 0.f);
	// Frontalstoss hat keinen Zwischenpunkt
	TestFalse(TEXT("Frontalstoss ohne Zwischenpunkt"), Main->bHasWaypoint);

	// --- Verteidigung in der Tiefe: zwei Linien, Sicherung vorn ---
	const FMilStrategyPlan Depth = MilSim::Strategy::MakePlan(InDepth(), OwnArea(), EnemyCenter);
	TestTrue(TEXT("Verteidigung: zwei Staffeln mit je zwei Stuetzpunkten plus Sicherung"), Depth.Lanes.Num() == 5);
	TestTrue(TEXT("Ziel der Verteidigung ist die eigene vordere Linie, nicht der Gegner"),
		Depth.Objective.X > 0.f && Depth.Objective.X < EnemyCenter.X);
	int32 Screens = 0, Second = 0;
	for (const FMilStrategyLane& Lane : Depth.Lanes)
	{
		Screens += Lane.Task == EMilStrategyTask::Screen ? 1 : 0;
		Second += Lane.Echelon == 1 ? 1 : 0;
	}
	TestTrue(TEXT("Eine Sicherung"), Screens == 1);
	TestTrue(TEXT("Zwei Stuetzpunkte in der zweiten Linie"), Second == 2);
	// Die zweite Linie liegt hinter der ersten
	TestTrue(TEXT("Zweite Linie liegt hinter der ersten"), Depth.Lanes[2].Start.X < Depth.Lanes[0].Start.X);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategyAssignTest, "MilSim.Core.Strategy.Assignment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilStrategyAssignTest::RunTest(const FString& Parameters)
{
	using namespace MilStrategyTest;
	FMilStrategyPlan Plan = MilSim::Strategy::MakePlan(Frontal(), OwnArea(), EnemyCenter);

	// Zehn Verbaende, der staerkste zuerst erkennbar (Kampfwert aus KA-M6)
	TArray<FMilOrgId> Orgs;
	TArray<float> Strengths;
	for (int32 i = 0; i < 10; ++i)
	{
		Orgs.Add(Org(100 + i));
		Strengths.Add(100.f - i * 5.f);	// Org 100 am staerksten
	}
	MilSim::Strategy::AssignOrgs(Plan, Orgs, Strengths);
	TestTrue(TEXT("Jeder Verband hat einen Auftrag"), Plan.Assignments.Num() == 10);

	int32 MainCount = 0, FixCount = 0, ReserveCount = 0;
	for (const FMilStrategyAssignment& A : Plan.Assignments)
	{
		MainCount += A.Task == EMilStrategyTask::MainEffort ? 1 : 0;
		FixCount += A.Task == EMilStrategyTask::Fixing ? 1 : 0;
		ReserveCount += A.Task == EMilStrategyTask::Reserve ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Zehn Verbaende: Hauptstoss %d, Fesseln %d, Reserve %d"), MainCount, FixCount, ReserveCount));
	TestTrue(TEXT("Hauptstoss bekommt die meisten Verbaende"), MainCount > FixCount && MainCount >= 4);
	TestTrue(TEXT("Es gibt eine Reserve"), ReserveCount >= 1);
	TestTrue(TEXT("Alle verteilt"), MainCount + FixCount + ReserveCount == 10);

	// Der staerkste Verband steht im Hauptstoss, der schwaechste nicht
	TestTrue(TEXT("Staerkster Verband im Hauptstoss"), Plan.TaskOf(Org(100)) == EMilStrategyTask::MainEffort);
	TestTrue(TEXT("Schwaechster Verband nicht im Hauptstoss"), Plan.TaskOf(Org(109)) != EMilStrategyTask::MainEffort);
	TestTrue(TEXT("Hauptstoss-Verband steht im Schwerpunktstreifen"), Plan.LaneOf(Org(100)) == Plan.MainEffortLane);
	TestTrue(TEXT("Unbekannter Verband hat keinen Auftrag"), Plan.TaskOf(Org(999)) == EMilStrategyTask::None);

	// Deterministisch: gleiche Eingaben, gleiche Verteilung; gleiche Staerke -> Id entscheidet
	FMilStrategyPlan Again = MilSim::Strategy::MakePlan(Frontal(), OwnArea(), EnemyCenter);
	MilSim::Strategy::AssignOrgs(Again, Orgs, Strengths);
	bool bSame = Again.Assignments.Num() == Plan.Assignments.Num();
	for (int32 i = 0; bSame && i < Plan.Assignments.Num(); ++i)
	{
		bSame = Again.Assignments[i].Org == Plan.Assignments[i].Org && Again.Assignments[i].Lane == Plan.Assignments[i].Lane;
	}
	TestTrue(TEXT("Verteilung ist reproduzierbar"), bSame);

	TArray<float> Equal;
	Equal.Init(10.f, Orgs.Num());
	FMilStrategyPlan Tie = MilSim::Strategy::MakePlan(Frontal(), OwnArea(), EnemyCenter);
	MilSim::Strategy::AssignOrgs(Tie, Orgs, Equal);
	TestTrue(TEXT("Bei gleicher Staerke entscheidet die Id (kleinste zuerst in den Hauptstoss)"),
		Tie.TaskOf(Org(100)) == EMilStrategyTask::MainEffort);

	// Weniger Verbaende als Streifen: der Hauptstoss behaelt seinen Verband, niemand bleibt uebrig
	TArray<FMilOrgId> Few = { Org(1), Org(2) };
	TArray<float> FewStrengths = { 50.f, 10.f };
	FMilStrategyPlan Small = MilSim::Strategy::MakePlan(Frontal(), OwnArea(), EnemyCenter);
	MilSim::Strategy::AssignOrgs(Small, Few, FewStrengths);
	TestTrue(TEXT("Zwei Verbaende: beide verteilt"), Small.Assignments.Num() == 2);
	TestTrue(TEXT("Zwei Verbaende: der staerkere in den Hauptstoss"), Small.TaskOf(Org(1)) == EMilStrategyTask::MainEffort);

	// Ohne Verbaende bleibt der Plan leer, aber gueltig
	FMilStrategyPlan Empty = MilSim::Strategy::MakePlan(Frontal(), OwnArea(), EnemyCenter);
	MilSim::Strategy::AssignOrgs(Empty, {}, {});
	TestTrue(TEXT("Ohne Verbaende keine Zuordnung, Plan bleibt gueltig"), Empty.Assignments.IsEmpty() && Empty.IsValid());
	return true;
}

// ST-M4: Die Fuehrungs-KI handelt nach dem Plan. Vorher entschied jeder Verband allein nach Kontakt und
// Kraefteverhaeltnis - Reserve und Sicherung gingen von sich aus vor, und jeder griff die naechste Feindgruppe
// an, auch ausserhalb seines Streifens.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrategyPlanOrderTest, "MilSim.Core.Strategy.PlanOrder",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilStrategyPlanOrderTest::RunTest(const FString& Parameters)
{
	FMilOrgAIParams Params;
	Params.bCanAttack = true;
	Params.AttackRatio = 2.f;
	Params.AttackStrengthRatio = 2.f;
	Params.ClusterSize = 5000.f;

	// Ein Verband mit 100 Mann, Gegner nicht in Sicht
	FMilCommandAIPerception Perception;
	Perception.ActiveUnits = 100;
	Perception.InitialUnits = 100;
	Perception.OwnCentroid = FVector::ZeroVector;

	// --- Ohne Plan: Verhalten wie vor Kapitel ST ---
	TestTrue(TEXT("Ohne Plan und ohne Ziel: verteidigen (wie vor ST)"),
		MilSim::OrgAI::DecideCommand(Perception, Params).Mode == EMilCommandAIMode::Defend);

	// --- Mit Plan: Hauptstoss geht auf das Ziel seines Streifens vor ---
	FMilCommandAIPerception Main = Perception;
	Main.Plan.bValid = true;
	Main.Plan.Task = EMilStrategyTask::MainEffort;
	Main.Plan.AxisStart = FVector::ZeroVector;
	Main.Plan.AxisEnd = FVector(200000.f, 0.f, 0.f);
	Main.Plan.Target = Main.Plan.AxisEnd;
	Main.Plan.Width = 30000.f;
	const FMilCommandAIDecision MainDecision = MilSim::OrgAI::DecideCommand(Main, Params);
	TestTrue(TEXT("Hauptstoss greift an"), MainDecision.Mode == EMilCommandAIMode::Attack);
	TestTrue(TEXT("Ziel ist das Ende des eigenen Streifens"), MainDecision.Target.Equals(Main.Plan.Target, 1.f));

	// Umfassung: zuerst auf den Zwischenpunkt, dann auf das Ziel
	FMilCommandAIPerception Envelop = Main;
	Envelop.Plan.bHasWaypoint = true;
	Envelop.Plan.Waypoint = FVector(50000.f, 80000.f, 0.f);
	TestTrue(TEXT("Umfassung: erst zum Zwischenpunkt"),
		MilSim::OrgAI::DecideCommand(Envelop, Params).Target.Equals(Envelop.Plan.Waypoint, 1.f));
	// Am Zwischenpunkt angekommen: weiter auf das Ziel
	FMilCommandAIPerception AtWaypoint = Envelop;
	AtWaypoint.OwnCentroid = Envelop.Plan.Waypoint;
	TestTrue(TEXT("Am Zwischenpunkt: weiter auf das Ziel"),
		MilSim::OrgAI::DecideCommand(AtWaypoint, Params).Target.Equals(AtWaypoint.Plan.Target, 1.f));

	// --- Reserve bleibt ohne Kontakt in ihrem Raum ---
	FMilCommandAIPerception Reserve = Perception;
	Reserve.Plan.bValid = true;
	Reserve.Plan.Task = EMilStrategyTask::Reserve;
	Reserve.Plan.Area = FVector(-40000.f, 0.f, 0.f);
	Reserve.Plan.AreaRadius = 10000.f;
	Reserve.bHasObjective = true;
	Reserve.Objective = FVector(200000.f, 0.f, 0.f);	// Szenarioziel waere da - sie geht trotzdem nicht
	const FMilCommandAIDecision ReserveDecision = MilSim::OrgAI::DecideCommand(Reserve, Params);
	TestTrue(TEXT("Reserve haelt"), ReserveDecision.Mode == EMilCommandAIMode::Defend);
	TestTrue(TEXT("Reserve haelt im Verfuegungsraum"), ReserveDecision.Target.Equals(Reserve.Plan.Area, 1.f));
	// Ohne Plan waere sie vorgegangen (das Szenarioziel steht ja)
	FMilCommandAIPerception NoPlan = Reserve;
	NoPlan.Plan = FMilPlanOrder();
	TestTrue(TEXT("Ohne Plan greift derselbe Verband an (Verhalten vor ST)"),
		MilSim::OrgAI::DecideCommand(NoPlan, Params).Mode == EMilCommandAIMode::Attack);

	// --- Der Kontakt schlaegt den Plan: die Reserve wird angegriffen und verteidigt sich ---
	FMilCommandAIPerception Attacked = Reserve;
	FMilEnemyGroup Group;
	Group.Location = FVector(-35000.f, 2000.f, 0.f);
	Group.Count = 90;
	Attacked.Enemies.Add(Group);
	const FMilCommandAIDecision Fight = MilSim::OrgAI::DecideCommand(Attacked, Params);
	TestTrue(TEXT("Angegriffene Reserve verteidigt sich (Kontakt schlaegt den Plan)"),
		Fight.Mode == EMilCommandAIMode::Defend && Fight.Target.Equals(Attacked.OwnCentroid, 1.f));

	// --- Fesseln stoesst nicht durch, auch nicht bei Ueberlegenheit ---
	FMilCommandAIPerception Fixing = Main;
	FMilEnemyGroup Weak;
	Weak.Location = FVector(30000.f, 0.f, 0.f);
	Weak.Count = 10;		// 100 gegen 10: Angriffsschwelle weit uebertroffen
	Fixing.Enemies.Add(Weak);
	Fixing.Plan.Task = EMilStrategyTask::Fixing;
	TestTrue(TEXT("Fesseln bindet den Gegner statt durchzustossen"),
		MilSim::OrgAI::DecideCommand(Fixing, Params).Mode == EMilCommandAIMode::Defend);
	// Derselbe Verband als Schwerpunkt greift an
	FMilCommandAIPerception Spearhead = Fixing;
	Spearhead.Plan.Task = EMilStrategyTask::MainEffort;
	TestTrue(TEXT("Derselbe Verband als Schwerpunkt greift an"),
		MilSim::OrgAI::DecideCommand(Spearhead, Params).Mode == EMilCommandAIMode::Attack);

	// --- Zielwahl: Gruppen im eigenen Streifen zuerst ---
	FMilCommandAIPerception Choice = Main;
	FMilEnemyGroup Outside;		// naeher und schwaecher, aber ausserhalb des Streifens
	Outside.Location = FVector(20000.f, 90000.f, 0.f);
	Outside.Count = 5;
	FMilEnemyGroup Inside;		// weiter und staerker, aber im eigenen Streifen
	Inside.Location = FVector(60000.f, 3000.f, 0.f);
	Inside.Count = 20;
	Choice.Enemies = { Outside, Inside };
	const FMilCommandAIDecision InLane = MilSim::OrgAI::DecideCommand(Choice, Params);
	AddInfo(FString::Printf(TEXT("Zielwahl mit Streifen: %s (im Streifen %s, daneben %s)"),
		*InLane.Target.ToCompactString(), *Inside.Location.ToCompactString(), *Outside.Location.ToCompactString()));
	TestTrue(TEXT("Der Verband bleibt in seinem Streifen"), InLane.Target.Equals(Inside.Location, 1.f));
	// Ohne Plan nimmt er die naechste schwaechere Gruppe - auch quer ueber die Front
	FMilCommandAIPerception Free = Choice;
	Free.Plan = FMilPlanOrder();
	TestTrue(TEXT("Ohne Plan die schwaechste nahe Gruppe (Verhalten vor ST)"),
		MilSim::OrgAI::DecideCommand(Free, Params).Target.Equals(Outside.Location, 1.f));

	// --- Abstand zur Streifenachse ---
	TestTrue(TEXT("Punkt auf der Achse liegt im Streifen"), Main.Plan.IsInLane(FVector(100000.f, 0.f, 0.f)));
	TestTrue(TEXT("Punkt am Rand liegt im Streifen"), Main.Plan.IsInLane(FVector(100000.f, 14900.f, 0.f)));
	TestFalse(TEXT("Punkt jenseits des Randes nicht"), Main.Plan.IsInLane(FVector(100000.f, 16000.f, 0.f)));
	TestFalse(TEXT("Ohne Streifen ist nichts drin"), FMilPlanOrder().IsInLane(FVector::ZeroVector));

	// --- Die Verbands-KI: Reserve bleibt ohne Kontakt in ihrem Raum ---
	FMilOrgAIParams OrgParams;
	OrgParams.bCanSupport = true;
	OrgParams.bCanAttack = true;
	FMilOrgAIPerception Held;
	Held.InitialUnits = 30;
	Held.ActiveUnits = 30;
	Held.OwnCentroid = FVector::ZeroVector;
	Held.bThreatNearby = true;						// Verbuendete im Gefecht in der Naehe
	Held.ThreatCenter = FVector(60000.f, 0.f, 0.f);
	FMilOrgAIMemory Memory;
	MilSim::OrgAI::Decide(Memory, Held, OrgParams, 1.f);
	TestTrue(TEXT("Ohne Plan geht der Verband zur Unterstuetzung vor (wie vor ST)"), Memory.State == EMilOrgAIState::Support);

	FMilOrgAIMemory ReserveMemory;
	FMilOrgAIPerception AsReserve = Held;
	AsReserve.Plan.bValid = true;
	AsReserve.Plan.Task = EMilStrategyTask::Reserve;
	AsReserve.Plan.Area = FVector(-40000.f, 0.f, 0.f);
	const FMilOrgAIActions ReserveActions = MilSim::OrgAI::Decide(ReserveMemory, AsReserve, OrgParams, 1.f);
	TestTrue(TEXT("Als Reserve haelt er (keine Unterstuetzung von sich aus)"), ReserveMemory.State == EMilOrgAIState::Hold);
	TestTrue(TEXT("und verlegt in den Verfuegungsraum"),
		ReserveActions.bOrder && ReserveActions.OrderTarget.Equals(AsReserve.Plan.Area, 1.f));

	// Mit eigenem Kontakt gilt der Kontakt, nicht der Plan
	FMilOrgAIMemory ContactMemory;
	FMilOrgAIPerception ReserveInContact = AsReserve;
	ReserveInContact.bContact = true;
	ReserveInContact.KnownEnemies = 5;
	ReserveInContact.EnemyCentroid = FVector(5000.f, 0.f, 0.f);
	MilSim::OrgAI::Decide(ContactMemory, ReserveInContact, OrgParams, 1.f);
	TestTrue(TEXT("Reserve im Kontakt kaempft"),
		ContactMemory.State == EMilOrgAIState::Engage || ContactMemory.State == EMilOrgAIState::Attack);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
