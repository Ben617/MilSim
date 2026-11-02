#include "Misc/AutomationTest.h"
#include "MilMarch.h"
#include "MilCommandSubsystem.h"
#include "MilNavAreas.h"
#include "MilTacticalProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M10: Marscharten. Reine Funktionen.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMarchTypeTest, "MilSim.Core.MarchTypes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilMarchTypeTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::March;

	// Ohne gewaehlte Marschart darf sich nichts aendern. Das ist der Standard in den Auftragsoptionen, und
	// er gilt fuer jeden Marschbefehl im Spiel - ein Faktor ungleich 1 wuerde alles Bestehende verschieben
	// (genau das ist beim ersten Versuch passiert: sechs Tests fielen, weil "Strassenmarsch" der Standard war).
	TestEqual(TEXT("ohne Vorgabe volles Tempo"), SpeedFactor(EMilMarchType::Normal), 1.f);
	TestEqual(TEXT("ohne Vorgabe die gewohnten Abstaende"), SpacingFactor(EMilMarchType::Normal), 1.f);
	TestEqual(TEXT("ohne Vorgabe die gewohnten Wegkosten"), RoadCostFactor(EMilMarchType::Normal), 1.f);
	TestFalse(TEXT("ohne Vorgabe keine Vorausgruppe"), HasVanguard(EMilMarchType::Normal));
	TestFalse(TEXT("ohne Vorgabe keine Deckungssuche"), UsesCover(EMilMarchType::Normal));

	// Tempo: Eilmarsch am schnellsten, verdeckt am langsamsten
	TestTrue(TEXT("der Eilmarsch ist schneller als der Strassenmarsch"),
		SpeedFactor(EMilMarchType::Forced) > SpeedFactor(EMilMarchType::Road));
	TestTrue(TEXT("der verdeckte Marsch ist der langsamste"),
		SpeedFactor(EMilMarchType::Covered) < SpeedFactor(EMilMarchType::Combat));

	// Strassen: der Strassenmarsch sucht sie, der verdeckte Marsch meidet sie
	TestTrue(TEXT("der Strassenmarsch zieht Strassen an"), RoadCostFactor(EMilMarchType::Road) < 1.f);
	TestTrue(TEXT("der verdeckte Marsch meidet sie"), RoadCostFactor(EMilMarchType::Covered) > 1.f);

	// Abstaende: im Gefecht weit, auf der Strasse dicht
	TestTrue(TEXT("der Gefechtsmarsch geht mit weiten Abstaenden"),
		SpacingFactor(EMilMarchType::Combat) > SpacingFactor(EMilMarchType::Road));
	TestTrue(TEXT("der Strassenmarsch dichter als normal"), SpacingFactor(EMilMarchType::Road) < 1.f);

	// Kraft: Der Eilmarsch zehrt mehr, weil er schneller ist - die Erschoepfung haengt am Tempo, nicht an
	// einem eigenen Faktor. Das muss zusammenpassen, sonst waere der Eilmarsch gratis.
	TestTrue(TEXT("der Eilmarsch ist das schnellste Tempo"),
		SpeedFactor(EMilMarchType::Forced) > SpeedFactor(EMilMarchType::Cross));

	// Vorausgruppe nur dort, wo mit Feind zu rechnen ist
	TestTrue(TEXT("der Gefechtsmarsch hat eine Vorausgruppe"), HasVanguard(EMilMarchType::Combat));
	TestTrue(TEXT("der Gelaendemarsch auch"), HasVanguard(EMilMarchType::Cross));
	TestFalse(TEXT("der Strassenmarsch nicht"), HasVanguard(EMilMarchType::Road));
	TestTrue(TEXT("im Gefechtsmarsch laeuft sie weiter voraus"),
		VanguardDistanceCm(EMilMarchType::Combat) > VanguardDistanceCm(EMilMarchType::Cross));
	TestEqual(TEXT("ohne Vorausgruppe kein Abstand"), VanguardDistanceCm(EMilMarchType::Road), 0.f);

	// Verhalten bei Feindkontakt (es wohnt bei MilSim::Tactical, wo EMilContactBehavior zu Hause ist)
	TestEqual(TEXT("der Gefechtsmarsch nimmt den Kampf an"),
		MilSim::Tactical::ContactBehaviorForMarch(EMilMarchType::Combat), EMilContactBehavior::Attack);
	TestEqual(TEXT("der verdeckte Marsch weicht aus"),
		MilSim::Tactical::ContactBehaviorForMarch(EMilMarchType::Covered), EMilContactBehavior::Avoid);
	TestEqual(TEXT("der Eilmarsch will durch, nicht kaempfen"),
		MilSim::Tactical::ContactBehaviorForMarch(EMilMarchType::Forced), EMilContactBehavior::Avoid);
	TestEqual(TEXT("der Strassenmarsch beobachtet und meldet"),
		MilSim::Tactical::ContactBehaviorForMarch(EMilMarchType::Road), EMilContactBehavior::Observe);

	// Deckung nutzen kostet Tempo - das muss zusammenpassen
	TestTrue(TEXT("der verdeckte Marsch nutzt Deckung"), UsesCover(EMilMarchType::Covered));
	TestFalse(TEXT("der Eilmarsch nicht"), UsesCover(EMilMarchType::Forced));
	for (uint8 Index = 0; Index <= static_cast<uint8>(EMilMarchType::Combat); ++Index)
	{
		const EMilMarchType March = static_cast<EMilMarchType>(Index);
		if (UsesCover(March))
		{
			TestTrue(FString::Printf(TEXT("%s nutzt Deckung und ist darum langsamer als der Strassenmarsch"),
				MarchName(March)), SpeedFactor(March) < SpeedFactor(EMilMarchType::Road));
		}
	}
	return true;
}

// Die Wegkosten der Navmesh-Filter muessen zu den Faktoren der Marschart passen. Sonst sagt die reine
// Funktion das eine und der Weg tut das andere - und niemand merkt es.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMarchFilterTest, "MilSim.Core.MarchFilters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilMarchFilterTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::March;
	// Der verdeckte Marsch meidet Strassen: Faktor und Filterkosten sind dieselbe Zahl
	TestEqual(TEXT("Filterkosten des verdeckten Marsches passen zum Faktor"),
		UMilNavFilter_MarchCovered::RoadCost, RoadCostFactor(EMilMarchType::Covered));
	// Der Strassenmarsch zieht Strassen an: Gelaende kostet mehr als die Strasse (1), und zwar im Verhaeltnis
	// des Faktors (1 / 0,5 = 2)
	TestEqual(TEXT("Filterkosten des Strassenmarsches passen zum Faktor"),
		UMilNavFilter_MarchRoad::OffRoadCost, 1.f / RoadCostFactor(EMilMarchType::Road));

	// Zuordnung Marschart -> Filter
	TestEqual(TEXT("Strassenmarsch nimmt den Strassenfilter"),
		UMilCommandSubsystem::MarchFilter(EMilMarchType::Road), TSubclassOf<UNavigationQueryFilter>(UMilNavFilter_MarchRoad::StaticClass()));
	TestEqual(TEXT("verdeckter Marsch nimmt den Deckungsfilter"),
		UMilCommandSubsystem::MarchFilter(EMilMarchType::Covered), TSubclassOf<UNavigationQueryFilter>(UMilNavFilter_MarchCovered::StaticClass()));
	TestTrue(TEXT("der Gefechtsmarsch nimmt den kuerzesten Weg (kein Filter)"),
		UMilCommandSubsystem::MarchFilter(EMilMarchType::Combat) == nullptr);
	TestTrue(TEXT("ohne gewaehlte Marschart kein Filter"),
		UMilCommandSubsystem::MarchFilter(EMilMarchType::Normal) == nullptr);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
