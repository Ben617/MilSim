#include "Misc/AutomationTest.h"
#include "MilBallistics.h"
#include "MilCover.h"
#include "MilCoverBuild.h"
#include "MilStructure.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KA (Kampf in der Tiefe), KA-M1/KA-M3: Messgrundlage und Teildeckung.
// Vorher wirkte Deckung ueberhaupt nicht auf den Treffer: Die Streuung kam aus Haltung, Moral, Erfahrung,
// Erschoepfung, Bewegung und Verwundung, geschuetzt war nur, wer gar nicht zu sehen war. Dieser Test haelt in
// Zahlen fest, was Teildeckung aendert - frontal gegen die Oeffnung, seitlich hinter der Wand, von der Flanke.
namespace MilCombatCoverTest
{
	// Trefferquote von Schuessen mit Streuung HalfAngle auf einen Koerper (Zylinder) in Distance
	int32 CountHits(float Distance, float HalfAngle, float ExposedFraction, int32 Shots, int32 Seed = 12345)
	{
		constexpr float BodyRadius = 30.f;
		constexpr float BodyHeight = 180.f;
		const FVector Base(Distance, 0.f, 0.f);
		FRandomStream Random(Seed);
		int32 Hits = 0;
		for (int32 s = 0; s < Shots; ++s)
		{
			// Schuetze zielt auf die Mitte des freien Anteils (so wie es das Gefecht tut)
			const FVector Muzzle(0.f, 0.f, 150.f);
			const FVector Aim = Base + FVector(0.f, 0.f, BodyHeight * (1.f - 0.5f * FMath::Max(ExposedFraction, 0.05f)));
			const FVector Direction = MilSim::Ballistics::DisperseDirection(Aim - Muzzle, HalfAngle, Random);
			Hits += MilSim::Ballistics::IntersectVerticalCylinder(Muzzle, Direction, 2.f * Distance, Base, BodyRadius, BodyHeight,
				ExposedFraction) >= 0.f ? 1 : 0;
		}
		return Hits;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCombatCoverExposureTest, "MilSim.Core.CombatCover.Exposure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCombatCoverExposureTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Cover;
	// Fensterplatz: Wand nach Osten (Schutzrichtung +X), Schussfeld 55 Grad
	FMilCoverPoint Window;
	Window.Location = FVector::ZeroVector;
	Window.ProtectDirection = FVector(1.f, 0.f, 0.f);
	Window.Height = EMilCoverHeight::High;
	Window.Exposure = WindowExposure;
	Window.FireArc = 55.f;

	TestEqual(TEXT("Frontal durch das Fenster: nur der freie Anteil"), ExposureAgainst(Window, FVector(10000.f, 0.f, 0.f)), WindowExposure);
	// 57 Grad: noch innerhalb des Schutzwinkels (60), aber ausserhalb des Schussfeldes (55) -> die Wand deckt ganz
	const FVector Oblique(10000.f * FMath::Cos(FMath::DegreesToRadians(57.f)), 10000.f * FMath::Sin(FMath::DegreesToRadians(57.f)), 0.f);
	TestEqual(TEXT("Schraeg hinter der Wand: voll gedeckt"), ExposureAgainst(Window, Oblique), 0.f);
	TestEqual(TEXT("Von der Flanke: ungedeckt"), ExposureAgainst(Window, FVector(0.f, 10000.f, 0.f)), 1.f);
	TestEqual(TEXT("Von hinten: ungedeckt"), ExposureAgainst(Window, FVector(-10000.f, 0.f, 0.f)), 1.f);

	FMilCoverPoint Interior = Window;
	Interior.Exposure = InteriorExposure;
	Interior.FireArc = 0.f;
	TestEqual(TEXT("Innenraum: gegen Feuer aus der Schutzrichtung nicht beschiessbar"), ExposureAgainst(Interior, FVector(10000.f, 0.f, 0.f)), 0.f);

	// Trefferflaeche am Zylinder: der gedeckte Teil wird unten abgeschnitten
	const FVector Base(10000.f, 0.f, 0.f);
	const FVector Muzzle(0.f, 0.f, 150.f);
	const FVector ToBelly = (Base + FVector(0.f, 0.f, 90.f) - Muzzle).GetSafeNormal();
	const FVector ToHead = (Base + FVector(0.f, 0.f, 160.f) - Muzzle).GetSafeNormal();
	TestTrue(TEXT("Ungedeckt: Bauchtreffer"), MilSim::Ballistics::IntersectVerticalCylinder(Muzzle, ToBelly, 20000.f, Base, 30.f, 180.f) >= 0.f);
	TestTrue(TEXT("Teilgedeckt: Bauchhoehe liegt hinter der Bruestung"),
		MilSim::Ballistics::IntersectVerticalCylinder(Muzzle, ToBelly, 20000.f, Base, 30.f, 180.f, 0.35f) < 0.f);
	TestTrue(TEXT("Teilgedeckt: Kopf bleibt treffbar"),
		MilSim::Ballistics::IntersectVerticalCylinder(Muzzle, ToHead, 20000.f, Base, 30.f, 180.f, 0.35f) >= 0.f);
	TestTrue(TEXT("Voll gedeckt: kein Treffer"),
		MilSim::Ballistics::IntersectVerticalCylinder(Muzzle, ToHead, 20000.f, Base, 30.f, 180.f, 0.f) < 0.f);

	// Messgrundlage (KA-M1): Trefferquote auf 100 m mit 1 Grad Streuung
	constexpr int32 Shots = 2000;
	const int32 Open = MilCombatCoverTest::CountHits(10000.f, 1.f, 1.f, Shots);
	const int32 Window35 = MilCombatCoverTest::CountHits(10000.f, 1.f, WindowExposure, Shots);
	const int32 Wall10 = MilCombatCoverTest::CountHits(10000.f, 1.f, WallExposure, Shots);
	AddInfo(FString::Printf(TEXT("Trefferquote auf 100 m (1 Grad, %d Schuesse): frei %.1f %%, Fenster %.1f %%, Mauerkrone %.1f %%"),
		Shots, 100.f * Open / Shots, 100.f * Window35 / Shots, 100.f * Wall10 / Shots));
	TestTrue(FString::Printf(TEXT("Fensterdeckung senkt die Trefferquote (%d -> %d)"), Open, Window35), Window35 < Open);
	TestTrue(FString::Printf(TEXT("Mauerkrone deckt noch besser (%d)"), Wall10), Wall10 < Window35);
	TestTrue(TEXT("Teilgedeckt wird noch getroffen (das Gefecht friert nicht ein)"), Window35 > 0);
	return true;
}

// KA-M2: Deckungspunkte eines Bauwerks - Plaetze aller Geschosse und Aussenwaende
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCombatCoverStructureTest, "MilSim.Core.CombatCover.StructurePoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCombatCoverStructureTest::RunTest(const FString& Parameters)
{
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/%s.%s"), Name, Name));
	};
	const TCHAR* Names[] = { TEXT("DA_Building_House"), TEXT("DA_Building_School"), TEXT("DA_Building_Plattenbau"),
		TEXT("DA_Building_ChurchTower"), TEXT("DA_Building_Hangar"), TEXT("DA_Structure_Sandbag") };
	int32 TotalPoints = 0;
	for (const TCHAR* Name : Names)
	{
		const UMilStructureDefinition* Definition = Load(Name);
		if (!Definition)
		{
			AddInfo(FString::Printf(TEXT("%s: nicht vorhanden, uebersprungen"), Name));
			continue;
		}
		TArray<FMilCoverPoint> Points;
		MilSim::Cover::AppendStructurePoints(*Definition, FVector(1000.f, 2000.f, 0.f), 30.f, 7, Points);
		int32 Upstairs = 0, Basement = 0, Walls = 0, WithArc = 0;
		for (const FMilCoverPoint& Point : Points)
		{
			Upstairs += Point.Floor > 0 ? 1 : 0;
			Basement += Point.Floor < 0 ? 1 : 0;
			Walls += Point.Exposure == MilSim::Cover::WallExposure ? 1 : 0;
			WithArc += Point.FireArc > 0.f ? 1 : 0;
			TestEqual(TEXT("Bauwerk am Punkt vermerkt"), Point.StructureIndex, 7);
		}
		TotalPoints += Points.Num();
		AddInfo(FString::Printf(TEXT("%s (%d Geschosse): %d Punkte, davon %d in Obergeschossen, %d Keller, %d an der Wand, %d mit Schussfeld"),
			Name, Definition->Floors, Points.Num(), Upstairs, Basement, Walls, WithArc));
		TestTrue(FString::Printf(TEXT("%s: Deckungspunkte vorhanden"), Name), Points.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s: Aussenwand abgetastet"), Name), Walls > 0);
		if (Definition->Floors > 1)
		{
			TestTrue(FString::Printf(TEXT("%s: Deckung auch oben"), Name), Upstairs > 0);
			TestTrue(FString::Printf(TEXT("%s: Fenster mit Schussfeld"), Name), WithArc > 0);
		}
	}
	AddInfo(FString::Printf(TEXT("Messgrundlage KA-M1: %d Deckungspunkte aus dem Katalog (vorher 0 fuer jedes Gebaeude mit Geschossen)"), TotalPoints));
	TestTrue(TEXT("Katalog liefert Deckungspunkte"), TotalPoints > 0);

	// Wandabtastung: Schutzrichtung zeigt zur Wand, Punkte liegen ausserhalb des Grundrisses
	TArray<FMilCoverPoint> Wall;
	MilSim::Cover::AppendWallPoints(FVector::ZeroVector, 0.f, FVector2D(500.f, 300.f), 600.f, INDEX_NONE, Wall);
	TestTrue(TEXT("Wandpunkte erzeugt"), Wall.Num() >= 4);
	for (const FMilCoverPoint& Point : Wall)
	{
		TestTrue(TEXT("Punkt liegt vor der Wand"), FMath::Abs(Point.Location.X) > 500.f - 1.f || FMath::Abs(Point.Location.Y) > 300.f - 1.f);
		TestTrue(TEXT("Schutzrichtung zeigt zum Bauwerk"),
			FVector::DotProduct(Point.ProtectDirection, (FVector::ZeroVector - Point.Location).GetSafeNormal2D()) > 0.5f);
		TestTrue(TEXT("Hohe Deckung"), Point.Height == EMilCoverHeight::High);
	}
	return true;
}

// KA-M4/KA-M5: Gefahrenkarte mit Hoehenbaendern, Deckungswahl nach Wegkosten, Stellungswert
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCombatCoverChoiceTest, "MilSim.Core.CombatCover.ThreatAndChoice",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCombatCoverChoiceTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Cover;
	// --- Hoehenbaender (KA-M4) ---
	FMilThreatMap Map(1000.f, 300.f);
	Map.Add(FVector(500.f, 500.f, 1500.f), 1.f);	// Gegner im 5. Band (Dach eines Plattenbaus)
	const float OnStreet = Map.Sample(FVector(500.f, 500.f, 0.f));
	const float SameFloor = Map.Sample(FVector(500.f, 500.f, 1500.f));
	const float TwoAbove = Map.Sample(FVector(500.f, 500.f, 2100.f));
	const float DeepBelow = Map.Sample(FVector(500.f, 500.f, -900.f));
	AddInfo(FString::Printf(TEXT("Bedrohung durch einen Schuetzen im 5. Band: Strasse %.2f, gleiche Hoehe %.2f, zwei Baender darueber %.2f, Keller %.2f"),
		OnStreet, SameFloor, TwoAbove, DeepBelow));
	TestEqual(TEXT("Im eigenen Band voll"), SameFloor, 1.f);
	TestTrue(TEXT("Feuer von oben wirkt auf die Strasse"), OnStreet > 0.f && OnStreet < SameFloor);
	TestTrue(TEXT("Von unten nach oben wirkt es schwaecher"), TwoAbove < OnStreet);
	TestEqual(TEXT("Tief darunter wirkt nichts mehr"), DeepBelow, 0.f);
	TestEqual(TEXT("Eine Zelle je Eintrag (kein Verteilen im Raster)"), Map.NumCells(), 1);

	// --- Deckungswahl nach Wegkosten (KA-M5) ---
	// Soldat im Erdgeschoss eines Hauses (Bauwerk 1), Bedrohung im Osten. Zur Wahl: eine Mauer 15 m weiter auf
	// der Strasse, ein Fensterplatz im 2. OG des eigenen Hauses, derselbe Platz im Nachbarhaus, der Keller.
	TArray<FMilCoverPoint> Points;
	FMilCoverPoint Street;
	Street.Location = FVector(-2000.f, 0.f, 0.f);
	Street.ProtectDirection = FVector(1.f, 0.f, 0.f);
	Street.Height = EMilCoverHeight::Low;
	Street.Exposure = WallExposure;
	Points.Add(Street);					// 0
	FMilCoverPoint Own = Street;
	Own.Location = FVector(-500.f, 0.f, 600.f);
	Own.Floor = 2;
	Own.Height = EMilCoverHeight::High;
	Own.Exposure = WindowExposure;
	Own.FireArc = 55.f;
	Own.StructureIndex = 1;
	Points.Add(Own);					// 1
	FMilCoverPoint Neighbour = Own;
	Neighbour.Location = FVector(-600.f, 200.f, 600.f);
	Neighbour.StructureIndex = 2;
	Points.Add(Neighbour);				// 2

	FMilCoverPoint Basement = Own;
	Basement.Location = FVector(-500.f, 0.f, -240.f);
	Basement.Floor = -1;
	Basement.Exposure = InteriorExposure;
	Basement.FireArc = 0.f;
	Basement.StructureIndex = 1;
	Points.Add(Basement);				// 3

	const TArray<int32> All = { 0, 1, 2, 3 };
	const TArray<uint8> Free = { 0, 0, 0, 0 };
	const FVector Unit(-450.f, 0.f, 0.f);
	const FVector Threat(20000.f, 0.f, 0.f);

	FMilCoverChoice InHouse;
	InHouse.StructureIndex = 1;
	TestEqual(TEXT("Im Feuerkampf: Fensterplatz im eigenen Haus, nicht der Keller"),
		ChooseCover(Points, All, Free, Unit, Threat, 5000.f, InHouse), 1);
	TestEqual(TEXT("Eigenes Haus geht vor dem Nachbarhaus"),
		ChooseCover(Points, { 1, 2 }, { 0, 0, 0, 0 }, Unit, Threat, 5000.f, InHouse), 1);

	FMilCoverChoice Outside;
	TestEqual(TEXT("Von der Strasse aus: die Mauer dort, nicht zwei Treppen hoch"),
		ChooseCover(Points, All, Free, Unit, Threat, 5000.f, Outside), 0);

	FMilCoverChoice Shelled = InHouse;
	Shelled.bIndirectFire = true;
	Shelled.Floor = 2;
	TestEqual(TEXT("Unter Steilfeuer: in den Keller"),
		ChooseCover(Points, All, Free, Unit, Threat, 5000.f, Shelled), 3);

	// --- Stellungswert (KA-M5) ---
	const float ValueWindow = PositionValue(Own, Threat);
	FMilCoverPoint Interior = Own;
	Interior.Exposure = InteriorExposure;
	Interior.FireArc = 0.f;
	const float ValueInterior = PositionValue(Interior, Threat);
	FMilCoverPoint Roof = Own;
	Roof.Exposure = RoofExposure;
	Roof.FireArc = 0.f;
	Roof.Floor = 4;
	const float ValueRoof = PositionValue(Roof, Threat);
	const float ValueStreet = PositionValue(Points[0], Threat);
	AddInfo(FString::Printf(TEXT("Stellungswert gegen eine Bedrohung im Osten: Fenster 2. OG %.2f, Innenraum %.2f, Dach %.2f, Strasse %.2f"),
		ValueWindow, ValueInterior, ValueRoof, ValueStreet));
	TestTrue(TEXT("Fensterstellung besser als Innenraum (dort wirkt niemand)"), ValueWindow > ValueInterior);
	TestTrue(TEXT("Fensterstellung besser als das offene Dach"), ValueWindow > ValueRoof);
	TestTrue(TEXT("Alle Werte zwischen 0 und 1"), ValueWindow <= 1.f && ValueStreet >= 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
