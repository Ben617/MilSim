#include "Misc/AutomationTest.h"
#include "MilReports.h"
#include "MilCommandTypes.h"
#include "MilOrder.h"
#include "MilTacticalProfile.h"
#include "MilGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M12: Rückmeldung an den Spieler. Reine Funktionen.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReportUrgencyTest, "MilSim.Core.ReportUrgency",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilReportUrgencyTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Reports;

	// Der Kern der Einstufung: Was der Spieler tun muss, steht über dem, was nur geschieht.
	TestEqual(TEXT("ein nicht ausfuehrbarer Befehl ist dringend"),
		UrgencyOf(EMilReportKind::OrderImpossible), EMilReportUrgency::Urgent);
	TestEqual(TEXT("starker Widerstand ist dringend"),
		UrgencyOf(EMilReportKind::StrongResistance), EMilReportUrgency::Urgent);
	TestEqual(TEXT("ein Gegner in der Flanke ist dringend"),
		UrgencyOf(EMilReportKind::FlankThreat), EMilReportUrgency::Urgent);
	// Feindkontakt ist im Gefecht die Regel - er darf das Dringende nicht verdecken
	TestEqual(TEXT("Feindkontakt laeuft mit"),
		UrgencyOf(EMilReportKind::Contact), EMilReportUrgency::Routine);
	TestEqual(TEXT("ein Stellungswechsel ist wichtig, aber nicht dringend"),
		UrgencyOf(EMilReportKind::PositionChange), EMilReportUrgency::Important);

	// Dringendes steht länger
	TestTrue(TEXT("Dringendes steht laenger als Laufendes"),
		DisplaySeconds(EMilReportUrgency::Urgent) > DisplaySeconds(EMilReportUrgency::Routine));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReportRepeatTest, "MilSim.Core.ReportRepeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilReportRepeatTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Reports;

	// Noch nie gemeldet: immer durchlassen
	TestTrue(TEXT("die erste Meldung kommt immer"), ShouldReport(EMilReportKind::HeavyFire, 0.0, -1.0));
	// Anhaltendes nicht in jedem Takt
	TestFalse(TEXT("starkes Feuer kommt nicht nach 5 s wieder"), ShouldReport(EMilReportKind::HeavyFire, 5.0, 0.0));
	TestTrue(TEXT("starkes Feuer kommt nach 60 s wieder"), ShouldReport(EMilReportKind::HeavyFire, 61.0, 0.0));
	TestFalse(TEXT("Feindkontakt kommt nicht nach 5 s wieder"), ShouldReport(EMilReportKind::Contact, 5.0, 0.0));
	TestTrue(TEXT("Feindkontakt kommt nach 30 s wieder"), ShouldReport(EMilReportKind::Contact, 31.0, 0.0));

	// Einmaliges hat keine Sperre: Zwei abgelehnte Befehle hintereinander sind zwei Meldungen. Eine Sperre
	// würde hier die zweite echte Meldung verschlucken - der Spieler wüsste nicht, dass sein zweiter Befehl
	// auch nicht ausgeführt wurde.
	TestTrue(TEXT("der zweite abgelehnte Befehl wird auch gemeldet"),
		ShouldReport(EMilReportKind::OrderImpossible, 0.5, 0.0));
	TestTrue(TEXT("der zweite gescheiterte Auftrag wird auch gemeldet"),
		ShouldReport(EMilReportKind::OrderFailed, 0.1, 0.0));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFlankThreatTest, "MilSim.Core.FlankThreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilFlankThreatTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Reports;
	const FVector2D Own(0.f, 0.f);

	// Verband blickt nach Osten (Yaw 0)
	TestEqual(TEXT("genau vorn sind es 0 Grad"), ThreatBearing(0.f, Own, FVector2D(1000.f, 0.f)), 0.f, 0.1f);
	TestEqual(TEXT("genau hinten sind es 180 Grad"), ThreatBearing(0.f, Own, FVector2D(-1000.f, 0.f)), 180.f, 0.1f);
	TestEqual(TEXT("genau seitlich sind es 90 Grad"), ThreatBearing(0.f, Own, FVector2D(0.f, 1000.f)), 90.f, 0.1f);
	// Die Seite spielt keine Rolle - links und rechts sind beides Flanke
	TestEqual(TEXT("die andere Seite ergibt denselben Winkel"),
		ThreatBearing(0.f, Own, FVector2D(0.f, -1000.f)), 90.f, 0.1f);

	TestFalse(TEXT("vorn ist keine Flanke"), IsFlankThreat(0.f, Own, FVector2D(1000.f, 0.f)));
	TestFalse(TEXT("knapp daneben ist keine Flanke"), IsFlankThreat(0.f, Own, FVector2D(1000.f, 300.f)));
	TestTrue(TEXT("seitlich ist Flanke"), IsFlankThreat(0.f, Own, FVector2D(0.f, 1000.f)));
	TestTrue(TEXT("im Ruecken ist Flanke"), IsFlankThreat(0.f, Own, FVector2D(-1000.f, 0.f)));

	// Gedrehter Verband: dieselbe Lage, andere Bewertung. Das ist der Zweck der Blickrichtung.
	TestFalse(TEXT("nach Norden blickend ist der Gegner im Norden vorn"),
		IsFlankThreat(90.f, Own, FVector2D(0.f, 1000.f)));
	TestTrue(TEXT("nach Norden blickend ist der Gegner im Osten Flanke"),
		IsFlankThreat(90.f, Own, FVector2D(1000.f, 0.f)));

	// Gleicher Ort: keine Richtung, also keine Flankenmeldung
	TestFalse(TEXT("ohne Abstand keine Flanke"), IsFlankThreat(0.f, Own, Own));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrongResistanceTest, "MilSim.Core.StrongResistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilStrongResistanceTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Reports;

	TestFalse(TEXT("gleich starker Gegner ohne Verluste ist kein starker Widerstand"),
		IsStrongResistance(1.f, 0.f));
	TestTrue(TEXT("klar ueberlegener Gegner ist starker Widerstand"), IsStrongResistance(2.f, 0.f));
	TestTrue(TEXT("eigene Verluste sind starker Widerstand, auch ohne Ueberlegenheit"),
		IsStrongResistance(0.5f, 0.3f));
	// Unbekannte Feindstärke darf nichts vermuten: Nur die eigenen Verluste zählen dann.
	TestFalse(TEXT("unbekannte Feindstaerke ohne Verluste meldet nichts"), IsStrongResistance(-1.f, 0.f));
	TestTrue(TEXT("unbekannte Feindstaerke mit Verlusten meldet"), IsStrongResistance(-1.f, 0.4f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCohesionRuleTest, "MilSim.Core.CohesionRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilCohesionRuleTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Reports;

	// "Auftrag fortsetzen" ist der Standardwert ohne Profil und darf nie warten
	TestFalse(TEXT("wer fortsetzt, wartet nie"), WaitsForStragglers(EMilCohesion::Continue, 5, 9));
	// "Einzelne warten": schon einer genuegt
	TestTrue(TEXT("Einzelne warten: einer genuegt"), WaitsForStragglers(EMilCohesion::WaitForEach, 1, 9));
	// "Gruppe wartet": erst ein Drittel. Ein einzelner Erschoepfter haelt den Verband nicht auf.
	TestFalse(TEXT("Gruppe wartet: einer von neun nicht"), WaitsForStragglers(EMilCohesion::WaitForGroup, 1, 9));
	TestTrue(TEXT("Gruppe wartet: drei von neun schon"), WaitsForStragglers(EMilCohesion::WaitForGroup, 3, 9));
	// Niemand zurueck, niemand wartet - auch nicht bei leeren Zahlen
	TestFalse(TEXT("ohne Nachzuegler wird nicht gewartet"), WaitsForStragglers(EMilCohesion::WaitForEach, 0, 9));
	TestFalse(TEXT("ohne Soldaten wird nicht gewartet"), WaitsForStragglers(EMilCohesion::WaitForEach, 1, 0));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReportReasonTextTest, "MilSim.Core.ReportReasonText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilReportReasonTextTest::RunTest(const FString& Parameters)
{
	// Jeder Ablehnungsgrund muss einen Text haben - sonst steht in der Meldung "Befehl nicht ausfuehrbar:"
	// und dahinter nichts.
	for (uint8 k = 1; k <= static_cast<uint8>(EMilCommandRejectReason::FormationNotAllowed); ++k)
	{
		const EMilCommandRejectReason Reason = static_cast<EMilCommandRejectReason>(k);
		TestTrue(*FString::Printf(TEXT("Ablehnungsgrund %s hat einen Text"), LexToString(Reason)),
			FCString::Strlen(RejectReasonText(Reason)) > 0);
	}
	TestEqual(TEXT("kein Grund, kein Text"), FString(RejectReasonText(EMilCommandRejectReason::None)), FString());

	// Abbruchgründe eines Auftrags: Die, die der Spieler braucht, haben einen Text.
	TestTrue(TEXT("Verlustgrenze hat einen Text"),
		FCString::Strlen(MilSim::Orders::ResultText(MilSimTags::OrderResult_Losses)) > 0);
	TestTrue(TEXT("Zeitgrenze hat einen Text"),
		FCString::Strlen(MilSim::Orders::ResultText(MilSimTags::OrderResult_Timeout)) > 0);
	// Abgelöst heißt: Der Spieler hat selbst einen neuen Befehl gegeben. Das ist kein Scheitern.
	TestEqual(TEXT("abgeloest ist kein Grund"),
		FString(MilSim::Orders::ResultText(MilSimTags::OrderResult_Superseded)), FString());

	return true;
}

#endif
