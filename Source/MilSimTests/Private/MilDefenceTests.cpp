#include "Misc/AutomationTest.h"
#include "MilDefence.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M8: Varianten der Verteidigung, Haltebedingungen, Verzoegerungslinien, Gruppenstellung.
// Reine Funktionen - ohne Welt pruefbar.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDefenceVariantTest, "MilSim.Core.DefenceVariants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilDefenceVariantTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Defence;

	// Wer sich nicht verraten will, feuert spaet
	TestTrue(TEXT("Hinterhang feuert spaeter als Stellung halten"),
		VariantEngageRangeFactor(EMilDefenceVariant::Reverse) < VariantEngageRangeFactor(EMilDefenceVariant::Hold));
	TestTrue(TEXT("Sichern feuert spaeter als Stellung halten"),
		VariantEngageRangeFactor(EMilDefenceVariant::Screen) < VariantEngageRangeFactor(EMilDefenceVariant::Hold));
	TestEqual(TEXT("Stuetzpunkt feuert auf volle Entfernung"),
		VariantEngageRangeFactor(EMilDefenceVariant::StrongPoint), 1.f);

	// Wer die Stellung wechselt, graebt sich nicht ein - und umgekehrt
	TestTrue(TEXT("Wechselstellungen wechseln"), VariantSwitchesPositions(EMilDefenceVariant::Mobile));
	TestFalse(TEXT("der Stuetzpunkt wechselt nicht"), VariantSwitchesPositions(EMilDefenceVariant::StrongPoint));
	TestEqual(TEXT("der Stuetzpunkt baut am weitesten aus"),
		VariantFortifyLevel(EMilDefenceVariant::StrongPoint), EMilFortifyLevel::Connected);
	TestEqual(TEXT("wer wechselt, kratzt nur Deckung"),
		VariantFortifyLevel(EMilDefenceVariant::Mobile), EMilFortifyLevel::Scrape);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilHoldConditionsTest, "MilSim.Core.HoldConditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilHoldConditionsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Defence;
	FMilHoldConditions None;
	TestTrue(TEXT("ohne Vorgaben ist die Bedingung leer"), None.IsDefault());
	TestEqual(TEXT("ohne Vorgabe wird gehalten"),
		ShouldReleasePosition(None, EMilDefenceVariant::Hold, 0.9f, 3600.f, 5.f), EMilReleaseReason::None);

	FMilHoldConditions Losses;
	Losses.ReleaseLossFraction = 0.4f;
	TestEqual(TEXT("unter der Verlustgrenze wird gehalten"),
		ShouldReleasePosition(Losses, EMilDefenceVariant::Hold, 0.3f, 0.f, 0.f), EMilReleaseReason::None);
	TestEqual(TEXT("an der Verlustgrenze wird aufgegeben"),
		ShouldReleasePosition(Losses, EMilDefenceVariant::Hold, 0.4f, 0.f, 0.f), EMilReleaseReason::Losses);

	FMilHoldConditions Timed;
	Timed.HoldSeconds = 600.f;
	TestEqual(TEXT("vor Ablauf wird gehalten"),
		ShouldReleasePosition(Timed, EMilDefenceVariant::Hold, 0.f, 599.f, 0.f), EMilReleaseReason::None);
	TestEqual(TEXT("nach Ablauf wird aufgegeben"),
		ShouldReleasePosition(Timed, EMilDefenceVariant::Hold, 0.f, 600.f, 0.f), EMilReleaseReason::TimeElapsed);

	// Der Stuetzpunkt weicht nicht vor Uebermacht, aber sehr wohl vor Verlusten: Sonst waere er nie aufgebbar.
	FMilHoldConditions Ratio;
	Ratio.ReleaseEnemyRatio = 3.f;
	Ratio.ReleaseLossFraction = 0.5f;
	TestEqual(TEXT("Verteidigung weicht dreifacher Uebermacht"),
		ShouldReleasePosition(Ratio, EMilDefenceVariant::Hold, 0.f, 0.f, 3.f), EMilReleaseReason::Overmatched);
	TestEqual(TEXT("der Stuetzpunkt weicht ihr nicht"),
		ShouldReleasePosition(Ratio, EMilDefenceVariant::StrongPoint, 0.f, 0.f, 3.f), EMilReleaseReason::None);
	TestEqual(TEXT("der Stuetzpunkt weicht aber seinen Verlusten"),
		ShouldReleasePosition(Ratio, EMilDefenceVariant::StrongPoint, 0.6f, 0.f, 3.f), EMilReleaseReason::Losses);
	// Sichern haelt den Raum, nicht den Punkt
	TestEqual(TEXT("Sichern weicht doppelter Uebermacht auch ohne Vorgabe"),
		ShouldReleasePosition(None, EMilDefenceVariant::Screen, 0.f, 0.f, 2.f), EMilReleaseReason::Overmatched);

	TestFalse(TEXT("ohne Erlaubnis wird nicht nachgestossen"), MayPursue(None, EMilDefenceVariant::Hold));
	FMilHoldConditions Pursue;
	Pursue.bAllowPursuit = true;
	TestTrue(TEXT("mit Erlaubnis schon"), MayPursue(Pursue, EMilDefenceVariant::Hold));
	TestTrue(TEXT("Sichern folgt ohnehin"), MayPursue(None, EMilDefenceVariant::Screen));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDelayLineTest, "MilSim.Core.DelayLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilDelayLineTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Defence;
	// Der Gegner kommt aus +X, der Verteidiger weicht nach -X aus. Linien in beliebiger Reihenfolge.
	const TArray<FVector2D> Lines = { { 0.f, 0.f }, { -20000.f, 500.f }, { -10000.f, -500.f }, { 10000.f, 0.f } };
	const FVector2D Forward(1.f, 0.f);

	FVector2D Next;
	TestTrue(TEXT("hinter der Ausgangslinie liegt eine weitere"),
		NextDelayLine(Lines, FVector2D(0.f, 0.f), Forward, Next));
	TestEqual(TEXT("und zwar die naechste, nicht die hinterste"), static_cast<float>(Next.X), -10000.f);

	TestTrue(TEXT("von dort geht es weiter nach hinten"),
		NextDelayLine(Lines, FVector2D(-10000.f, 0.f), Forward, Next));
	TestEqual(TEXT("zur letzten Linie"), static_cast<float>(Next.X), -20000.f);

	TestFalse(TEXT("hinter der letzten Linie gibt es keine mehr"),
		NextDelayLine(Lines, FVector2D(-20000.f, 0.f), Forward, Next));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGroupPositionTest, "MilSim.Core.GroupPosition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilGroupPositionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Defence;
	// Eine Gruppe: Fuehrer, MG-Schuetze, sechs Schuetzen
	TArray<EMilPositionRole> Group = { EMilPositionRole::Leader, EMilPositionRole::MachineGunner };
	for (int32 i = 0; i < 6; ++i)
	{
		Group.Add(EMilPositionRole::Rifleman);
	}

	TArray<FMilPlannedWork> Works;
	PlanGroupPosition(Group, EMilFortifyLevel::Foxhole, 0.f, Works);
	TestEqual(TEXT("jeder Soldat bekommt ein Bauwerk"), Works.Num(), Group.Num());

	// Der Fuehrer liegt hinter der Linie, nicht in ihr
	const FMilPlannedWork* Leader = Works.FindByPredicate([](const FMilPlannedWork& W) { return W.ForMember == 0; });
	if (!TestNotNull(TEXT("der Fuehrer ist eingeplant"), Leader))
	{
		return false;
	}
	TestTrue(TEXT("der Fuehrer liegt hinter der Linie"), Leader->Offset.X < -1000.f);
	TestEqual(TEXT("und in der Mitte"), static_cast<float>(Leader->Offset.Y), 0.f);

	// Das MG steht an der Flanke und schraeg
	const FMilPlannedWork* MG = Works.FindByPredicate([](const FMilPlannedWork& W) { return W.ForMember == 1; });
	if (!TestNotNull(TEXT("das MG ist eingeplant"), MG))
	{
		return false;
	}
	TestTrue(TEXT("das MG steht an der Flanke"), FMath::Abs(MG->Offset.Y) > 2000.f);
	TestTrue(TEXT("und hat ein schraeges Schussfeld"), FMath::Abs(MG->Yaw) > 10.f);

	// Keine zwei Bauwerke am selben Platz
	for (int32 A = 0; A < Works.Num(); ++A)
	{
		for (int32 B = A + 1; B < Works.Num(); ++B)
		{
			TestTrue(FString::Printf(TEXT("Bauwerk %d und %d liegen auseinander"), A, B),
				FVector2D::Distance(Works[A].Offset, Works[B].Offset) > 300.f);
		}
	}

	// Breite vorgegeben: die Linie wird enger
	TArray<FMilPlannedWork> Narrow;
	PlanGroupPosition(Group, EMilFortifyLevel::Foxhole, 3500.f, Narrow);
	float Widest = 0.f, WidestDefault = 0.f;
	for (const FMilPlannedWork& W : Narrow) { Widest = FMath::Max(Widest, FMath::Abs(W.Offset.Y)); }
	for (const FMilPlannedWork& W : Works) { WidestDefault = FMath::Max(WidestDefault, FMath::Abs(W.Offset.Y)); }
	TestTrue(FString::Printf(TEXT("vorgegebene Breite wirkt (%.0f statt %.0f cm)"), Widest * 2.f, WidestDefault * 2.f),
		Widest < WidestDefault);

	// Ausgebaut: Graeben zwischen den Loechern, die keinem Soldaten gehoeren
	TArray<FMilPlannedWork> Connected;
	PlanGroupPosition(Group, EMilFortifyLevel::Connected, 0.f, Connected);
	int32 Trenches = 0;
	for (const FMilPlannedWork& W : Connected)
	{
		Trenches += W.ForMember == INDEX_NONE ? 1 : 0;
	}
	TestEqual(TEXT("ein Grabenabschnitt weniger als Loecher in der Linie"), Trenches, 6);

	// Eine ganze Gruppe hat mehrere Fuehrer (Gruppenfuehrer und zwei Truppfuehrer). Sie muessen nebeneinander
	// hinter der Linie liegen, nicht uebereinander - genau das war der Fehler, den erst der Spieltest fand.
	TArray<EMilPositionRole> WithLeaders = { EMilPositionRole::Leader, EMilPositionRole::Leader, EMilPositionRole::Leader,
		EMilPositionRole::MachineGunner };
	for (int32 i = 0; i < 5; ++i)
	{
		WithLeaders.Add(EMilPositionRole::Rifleman);
	}
	TArray<FMilPlannedWork> Three;
	PlanGroupPosition(WithLeaders, EMilFortifyLevel::Foxhole, 0.f, Three);
	TestEqual(TEXT("jeder der neun Soldaten bekommt ein Bauwerk"), Three.Num(), WithLeaders.Num());
	for (int32 A = 0; A < Three.Num(); ++A)
	{
		for (int32 B = A + 1; B < Three.Num(); ++B)
		{
			TestTrue(FString::Printf(TEXT("Platz %d und %d liegen auseinander (%.0f cm)"), A, B,
				FVector2D::Distance(Three[A].Offset, Three[B].Offset)),
				FVector2D::Distance(Three[A].Offset, Three[B].Offset) > 300.f);
		}
	}
	// und alle drei liegen hinter der Linie
	int32 Behind = 0;
	for (const FMilPlannedWork& W : Three)
	{
		Behind += W.Offset.X < -1000.f ? 1 : 0;
	}
	TestEqual(TEXT("alle drei Fuehrer liegen hinter der Linie"), Behind, 3);

	// Einzelner Soldat: ein Loch, keine Graeben
	TArray<FMilPlannedWork> Single;
	const TArray<EMilPositionRole> One = { EMilPositionRole::Rifleman };
	PlanGroupPosition(One, EMilFortifyLevel::Connected, 0.f, Single);
	TestEqual(TEXT("ein Soldat bekommt ein Bauwerk"), Single.Num(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
