#include "Misc/AutomationTest.h"
#include "MilSituationMap.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel ST, ST-M6: die Abbildung der Lagekarte. Zoom 1 zeigt die ganze Karte, hoehere Stufen einen
// Ausschnitt, der immer innerhalb der Karte bleibt. Welt +X liegt oben, Welt +Y rechts (wie die Minimap).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSituationMapLayoutTest, "MilSim.Core.SituationMap.Layout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSituationMapLayoutTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::SituationMap;
	// Karte 400 m x 200 m (X = Nord-Sued, Y = Ost-West), Bild 1920 x 1080
	const FBox2D World(FVector2D(-20000.f, -10000.f), FVector2D(20000.f, 10000.f));
	const FVector2D Viewport(1920.f, 1080.f);

	FView View;
	MilSim::Minimap::FLayout L = MakeLayout(World, View, Viewport, 48.f);
	if (!TestTrue(TEXT("Abbildung gueltig"), L.IsValid()))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Zoom 1: Bildgroesse %.0f x %.0f, Ursprung %.0f / %.0f"),
		L.Size.X, L.Size.Y, L.Origin.X, L.Origin.Y));
	TestTrue(TEXT("Zoom 1 zeigt die ganze Karte"), L.World.Min.Equals(World.Min, 1.f) && L.World.Max.Equals(World.Max, 1.f));
	// Karte ist doppelt so lang (X) wie breit (Y): auf dem Bildschirm also hoeher als breit
	TestTrue(TEXT("Seitenverhaeltnis der Welt gewahrt"), FMath::IsNearlyEqual(L.Size.Y / L.Size.X, 2.f, 0.01f));
	TestTrue(TEXT("Karte passt in das Bild (mit Rand)"),
		L.Size.Y <= Viewport.Y - 96.f + 1.f && L.Size.X <= Viewport.X - 96.f + 1.f);
	TestTrue(TEXT("Karte liegt mittig"),
		FMath::IsNearlyEqual(L.Origin.X * 2.f + L.Size.X, Viewport.X, 1.f)
		&& FMath::IsNearlyEqual(L.Origin.Y * 2.f + L.Size.Y, Viewport.Y, 1.f));

	// Die Kartenmitte liegt in der Bildmitte, Norden oben, Osten rechts
	const FVector2D Centre = L.WorldToScreen(FVector(0.0, 0.0, 0.0));
	TestTrue(TEXT("Kartenmitte in der Bildmitte"), Centre.Equals(Viewport * 0.5, 1.0));
	TestTrue(TEXT("Welt +X liegt oben"), L.WorldToScreen(FVector(10000.0, 0.0, 0.0)).Y < Centre.Y);
	TestTrue(TEXT("Welt +Y liegt rechts"), L.WorldToScreen(FVector(0.0, 5000.0, 0.0)).X > Centre.X);
	// Hin und zurueck
	const FVector Back = L.ScreenToWorld(L.WorldToScreen(FVector(7000.0, -3000.0, 0.0)));
	TestTrue(TEXT("Bildschirm -> Welt ist die Umkehrung"), Back.Equals(FVector(7000.0, -3000.0, 0.0), 50.0));

	// --- Grenzen des Ausschnitts ---
	FView Far;
	Far.Zoom = 0.1f;			// zu weit heraus
	Far.Center = FVector2D(500000.f, -500000.f);	// weit ausserhalb
	Far.Clamp(World);
	TestTrue(TEXT("Zoom wird nach unten begrenzt"), FMath::IsNearlyEqual(Far.Zoom, FView::MinZoom));
	TestTrue(TEXT("Bei Zoom 1 ist der Mittelpunkt die Kartenmitte"), Far.Center.Equals(FVector2D::ZeroVector, 1.f));
	FView Close;
	Close.Zoom = 100.f;
	Close.Clamp(World);
	TestTrue(TEXT("Zoom wird nach oben begrenzt"), FMath::IsNearlyEqual(Close.Zoom, FView::MaxZoom));

	FView Edge;
	Edge.Zoom = 4.f;
	Edge.Center = FVector2D(1000000.f, 0.f);	// weit im Norden
	Edge.Clamp(World);
	const FBox2D Visible = Edge.Visible(World);
	AddInfo(FString::Printf(TEXT("Zoom 4 am Nordrand: Ausschnitt X %.0f..%.0f, Y %.0f..%.0f"),
		Visible.Min.X, Visible.Max.X, Visible.Min.Y, Visible.Max.Y));
	TestTrue(TEXT("Ausschnitt bleibt in der Karte"),
		Visible.Min.X >= World.Min.X - 1.f && Visible.Max.X <= World.Max.X + 1.f
		&& Visible.Min.Y >= World.Min.Y - 1.f && Visible.Max.Y <= World.Max.Y + 1.f);
	TestTrue(TEXT("Ausschnitt ist ein Viertel der Kantenlaenge"),
		FMath::IsNearlyEqual(static_cast<float>(Visible.GetSize().X), 10000.f, 1.f));
	TestTrue(TEXT("und stoesst am Nordrand an"), FMath::IsNearlyEqual(static_cast<float>(Visible.Max.X), 20000.f, 1.f));

	// --- Verschieben ---
	FView Pan;
	Pan.Zoom = 4.f;
	Pan.Clamp(World);
	const FVector2D Before = Pan.Center;
	Pan.Pan(World, FVector2D(0.5f, 0.f));		// halber Ausschnitt nach rechts = Welt +Y
	TestTrue(TEXT("Nach rechts verschieben heisst Welt +Y"), Pan.Center.Y > Before.Y && FMath::IsNearlyEqual(static_cast<float>(Pan.Center.X), static_cast<float>(Before.X), 1.f));
	Pan.Pan(World, FVector2D(0.f, 0.5f));		// nach oben = Welt +X
	TestTrue(TEXT("Nach oben verschieben heisst Welt +X"), Pan.Center.X > Before.X);
	for (int32 i = 0; i < 20; ++i)
	{
		Pan.Pan(World, FVector2D(1.f, 1.f));	// gegen die Ecke
	}
	const FBox2D Corner = Pan.Visible(World);
	TestTrue(TEXT("Verschieben laeuft nicht aus der Karte heraus"),
		Corner.Max.X <= World.Max.X + 1.f && Corner.Max.Y <= World.Max.Y + 1.f);

	// --- Zoomen auf den Mauszeiger: der Weltpunkt darunter bleibt stehen ---
	FView Mouse;
	Mouse.Clamp(World);
	MilSim::Minimap::FLayout ML = MakeLayout(World, Mouse, Viewport, 48.f);
	const FVector2D Screen = ML.Origin + ML.Size * FVector2D(0.25, 0.75);	// irgendwo links unten
	const FVector Under = ML.ScreenToWorld(Screen);
	ZoomAt(Mouse, World, ML, Screen, 3.f);
	ML = MakeLayout(World, Mouse, Viewport, 48.f);
	const FVector2D Now = ML.WorldToScreen(Under);
	AddInfo(FString::Printf(TEXT("Zoom auf den Zeiger: Zoom %.2f, Punkt wandert um %.1f Pixel"),
		Mouse.Zoom, FVector2D::Distance(Now, Screen)));
	TestTrue(TEXT("Zoom auf den Zeiger vergroessert"), Mouse.Zoom > 1.f);
	TestTrue(TEXT("Der Weltpunkt unter dem Zeiger bleibt an seiner Stelle"), FVector2D::Distance(Now, Screen) < 2.f);
	// Herauszoomen bis zum Anschlag endet bei der ganzen Karte
	for (int32 i = 0; i < 40; ++i)
	{
		ZoomAt(Mouse, World, ML, Screen, -1.f);
		ML = MakeLayout(World, Mouse, Viewport, 48.f);
	}
	TestTrue(TEXT("Herauszoomen endet bei der ganzen Karte"),
		FMath::IsNearlyEqual(Mouse.Zoom, FView::MinZoom) && ML.World.Min.Equals(World.Min, 1.f));

	// Ohne gueltige Karte bleibt die Abbildung ungueltig (statt zu raten)
	TestFalse(TEXT("Ohne Karte keine Abbildung"), MakeLayout(FBox2D(ForceInit), FView(), Viewport, 48.f).IsValid());
	return true;
}

// ST-M6: Ebenenwahl und Treffer auf ein Zeichen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSituationMapPickTest, "MilSim.Core.SituationMap.Pick",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSituationMapPickTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::SituationMap;
	// --- Ebenen: Anschlag an den Enden, kein Umlauf ---
	TestTrue(TEXT("Von der Gruppe eine Ebene hoeher ist der Zug"), StepLevel(ELevel::Squad, 1) == ELevel::Platoon);
	TestTrue(TEXT("Unter der Gruppe geht es nicht weiter"), StepLevel(ELevel::Squad, -1) == ELevel::Squad);
	TestTrue(TEXT("Ueber dem Bataillon geht es nicht weiter"), StepLevel(ELevel::Battalion, 1) == ELevel::Battalion);
	TestTrue(TEXT("Zwei Stufen unter dem Bataillon ist der Zug"), StepLevel(ELevel::Battalion, -2) == ELevel::Platoon);
	TestTrue(TEXT("Jede Ebene hat einen Gliederungs-Tag"),
		FString(EchelonTagName(ELevel::Company)) == TEXT("MilSim.Echelon.Company")
		&& FString(EchelonTagName(ELevel::Battalion)) == TEXT("MilSim.Echelon.Battalion"));
	TestTrue(TEXT("und einen deutschen Namen"), FString(LevelName(ELevel::Platoon)) == TEXT("Zug"));

	// --- Treffer auf ein Zeichen ---
	const FBox2D World(FVector2D(-20000.f, -20000.f), FVector2D(20000.f, 20000.f));
	FView View;
	View.Clamp(World);
	const MilSim::Minimap::FLayout L = MakeLayout(World, View, FVector2D(1000.f, 1000.f), 0.f);
	const TArray<FVector> Locations = {
		FVector(0.0, 0.0, 0.0),				// Bildmitte
		FVector(10000.0, 10000.0, 0.0),		// Nordosten
		FVector(-10000.0, 0.0, 0.0),		// Sueden
	};
	const FVector2D Middle = L.WorldToScreen(Locations[0]);
	TestTrue(TEXT("Klick auf das Zeichen trifft es"), FindSymbolAt(L, Locations, Middle, 20.f) == 0);
	TestTrue(TEXT("Klick dicht daneben trifft noch"), FindSymbolAt(L, Locations, Middle + FVector2D(8.f, 0.f), 20.f) == 0);
	TestTrue(TEXT("Klick weit daneben trifft nichts"),
		FindSymbolAt(L, Locations, Middle + FVector2D(100.f, 100.f), 20.f) == INDEX_NONE);
	TestTrue(TEXT("Von zwei Zeichen trifft das naehere"),
		FindSymbolAt(L, Locations, L.WorldToScreen(Locations[1]) + FVector2D(3.f, 0.f), 40.f) == 1);
	TestTrue(TEXT("Ohne Zeichen kein Treffer"), FindSymbolAt(L, {}, Middle, 20.f) == INDEX_NONE);
	TestTrue(TEXT("Ohne gueltige Abbildung kein Treffer"),
		FindSymbolAt(MilSim::Minimap::FLayout(), Locations, Middle, 20.f) == INDEX_NONE);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
