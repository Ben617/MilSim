#include "Misc/AutomationTest.h"
#include "UObject/GCObjectScopeGuard.h"
#include "GameplayTagContainer.h"
#include "MilWorldDescription.h"
#include "MilWorldPreview.h"
#include "MilStructure.h"
#include "MilPreparedPositions.h"
#include "MilLineSimplify.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KE (KE-M1): Das Vorschaubild des Karteneditors hat das Seitenverhaeltnis der Karte (vorher feste 4:3-Flaeche
// - verzerrt), die laengere Seite bekommt die verlangte Pixelzahl, und Bild <-> Welt rechnen verlustfrei hin und zurueck.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMapEditorAspectTest, "MilSim.Core.MapEditor.Aspect",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMapEditorAspectTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Terrain = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
	struct FCase { float X, Y; };
	for (const FCase Case : { FCase{ 3000.f, 3000.f }, FCase{ 20000.f, 40000.f }, FCase{ 4000.f, 2000.f } })
	{
		UMilWorldDescription* World = NewObject<UMilWorldDescription>();
		FGCObjectScopeGuard Guard(World);
		World->InitGrid(Case.X, Case.Y, Case.X > 10000.f ? 100.f : 20.f, Case.X > 10000.f ? 200.f : 40.f, Terrain);
		const int32 SizeX = MilSim::WorldPreview::SizeXForLongSide(*World, 1024);
		TArray<FColor> Pixels;
		int32 SizeY = 0;
		MilSim::WorldPreview::Render(*World, SizeX, Pixels, SizeY);
		const FString Name = FString::Printf(TEXT("%.0f x %.0f m"), Case.X, Case.Y);
		TestTrue(*(Name + TEXT(": laengere Seite 1024")), FMath::Abs(FMath::Max(SizeX, SizeY) - 1024) <= 2);
		// Bildbreite = Ost-West (Welt-Y), Bildhoehe = Nord-Sued (Welt-X), wie die Karte im Spiel
		TestEqual(*(Name + TEXT(": Seitenverhaeltnis wie die Karte")), static_cast<double>(SizeX) / SizeY, static_cast<double>(Case.Y) / Case.X, 0.01);
		for (const FVector2D Pixel : { FVector2D(0, 0), FVector2D(SizeX - 1, SizeY - 1), FVector2D(SizeX * 0.3, SizeY * 0.7) })
		{
			const FVector2D Back = MilSim::WorldPreview::WorldToImage(*World, SizeX, SizeY, MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, Pixel));
			TestTrue(*FString::Printf(TEXT("%s: Bild -> Welt -> Bild (%s)"), *Name, *Pixel.ToString()), Back.Equals(Pixel, 0.01));
		}
		// Norden oben: obere Bildkante = groesstes X der Welt; Osten rechts: rechte Bildkante = groesstes Y
		// (Spieltest 2026-11-16: vorher an der Diagonale gespiegelt)
		const FVector2D Top = MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, FVector2D(0, 0));
		const FVector2D Bottom = MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, FVector2D(0, SizeY - 1));
		const FVector2D Right = MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, FVector2D(SizeX - 1, 0));
		TestTrue(*(Name + TEXT(": Norden (+X) oben")), Top.X > Bottom.X);
		TestTrue(*(Name + TEXT(": Osten (+Y) rechts")), Right.Y > Top.Y);
	}
	return true;
}


// KE-M2: Ausschnitt (Zoomen und Verschieben). Der Ausschnitt bleibt auf der Karte, Bild <-> Welt rechnen im Ausschnitt
// verlustfrei, und beim Zoomen um einen Punkt bleibt dieser an derselben Bildstelle.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMapEditorViewTest, "MilSim.Core.MapEditor.View",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMapEditorViewTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::WorldPreview;
	const FGameplayTag Terrain = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	FGCObjectScopeGuard Guard(World);
	World->InitGrid(20000.f, 40000.f, 100.f, 200.f, Terrain);
	const FView Full = FullView(*World);
	TestTrue(TEXT("ganze Karte = Kartengroesse"), Full.SizeCm.Equals(World->HeightField.SizeCm(), 1.0) && Full.MinCm.Equals(World->OriginCm(), 1.0));

	const int32 SizeX = SizeXForLongSide(*World, 1024), SizeY = 1024;
	// Ausschnitt in der Mitte, 4fach
	const FVector2D Centre = World->OriginCm() + Full.SizeCm * 0.5;
	const FView Mid = MakeView(*World, Centre, 4.0);
	TestTrue(TEXT("4fach: Groesse ein Viertel"), Mid.SizeCm.Equals(Full.SizeCm / 4.0, 1.0));
	TestTrue(TEXT("4fach: Mitte bleibt"), (Mid.MinCm + Mid.SizeCm * 0.5).Equals(Centre, 1.0));
	for (const FVector2D Pixel : { FVector2D(0, 0), FVector2D(SizeX - 1, SizeY - 1), FVector2D(SizeX * 0.3, SizeY * 0.7) })
	{
		const FVector2D Back = WorldToImageView(Mid, SizeX, SizeY, ImageToWorldView(Mid, SizeX, SizeY, Pixel));
		TestTrue(*FString::Printf(TEXT("Ausschnitt: Bild -> Welt -> Bild (%s)"), *Pixel.ToString()), Back.Equals(Pixel, 0.01));
	}
	// Ausschnitt am Rand wird auf die Karte geschoben
	const FView Corner = MakeView(*World, World->OriginCm() - FVector2D(100000.0, 100000.0), 8.0);
	TestTrue(TEXT("Rand: Ausschnitt beginnt an der Kartenecke"), Corner.MinCm.Equals(World->OriginCm(), 1.0));
	const FView Far = MakeView(*World, World->OriginCm() + Full.SizeCm * 2.0, 8.0);
	TestTrue(TEXT("Rand: Ausschnitt endet an der gegenueberliegenden Ecke"), (Far.MinCm + Far.SizeCm).Equals(World->OriginCm() + Full.SizeCm, 1.0));
	// Zoomen um einen Punkt: Punkt bleibt an seiner Bildstelle (solange der Ausschnitt nicht am Rand anstoesst)
	const FVector2D Anchor = Centre + FVector2D(1000.0, -2000.0);
	const FVector2D Before = WorldToImageView(Mid, SizeX, SizeY, Anchor);
	const FView Zoomed = ZoomViewAt(*World, Mid, Anchor, 6.0);
	const FVector2D After = WorldToImageView(Zoomed, SizeX, SizeY, Anchor);
	TestTrue(*FString::Printf(TEXT("Zoom um den Mauszeiger: %s -> %s"), *Before.ToString(), *After.ToString()), Before.Equals(After, 0.5));
	TestTrue(TEXT("Zoom 6fach: Groesse ein Sechstel"), Zoomed.SizeCm.Equals(Full.SizeCm / 6.0, 1.0));
	// Herauszoomen bis ganz: wieder die ganze Karte
	const FView Out = ZoomViewAt(*World, Zoomed, Anchor, 1.0);
	TestTrue(TEXT("Zoom 1: ganze Karte"), Out.MinCm.Equals(Full.MinCm, 1.0) && Out.SizeCm.Equals(Full.SizeCm, 1.0));
	// Zeichnen im Ausschnitt liefert das volle Bild
	TArray<FColor> Pixels;
	RenderView(*World, Mid, 256, 512, Pixels);
	TestEqual(TEXT("RenderView: Pixelzahl"), Pixels.Num(), 256 * 512);
	return true;
}


// KE-M3: Befestigungen und Minenfelder in der Weltbeschreibung. Rundreise ueber dieselbe Speicherform wie der
// Spielstand (Serialize mit Feldnamen), Entfernen am Ort, und eine alte Karte (vor KE-M3 gespeichert) laedt ohne
// Befestigungen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMapEditorFortDataTest, "MilSim.Core.MapEditor.FortData",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMapEditorFortDataTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Terrain = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
	UMilStructureDefinition* Trench = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Structure_TrenchShallow.DA_Structure_TrenchShallow"));
	UMilStructureDefinition* Bunker = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Structure_Bunker.DA_Structure_Bunker"));
	if (!TestNotNull(TEXT("Graben geladen"), Trench) || !TestNotNull(TEXT("Bunker geladen"), Bunker))
	{
		return false;
	}
	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	FGCObjectScopeGuard Guard(World);
	World->InitGrid(3000.f, 3000.f, 20.f, 40.f, Terrain);
	const FVector2D C = World->OriginCm() + World->HeightField.SizeCm() * 0.5;
	TestEqual(TEXT("ohne Definition nichts"), World->AddFortification(nullptr, { C }, 0.f, 0), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Graben"), World->AddFortification(Trench, { C, C + FVector2D(3000.0, 0.0), C + FVector2D(6000.0, 1000.0) }, 0.f, 0, true), 0);
	TestEqual(TEXT("Bunker"), World->AddFortification(Bunker, { C + FVector2D(0.0, 10000.0) }, 45.f, 1), 1);
	TestEqual(TEXT("Minenfeld"), World->AddMinefield(1, C + FVector2D(0.0, -20000.0), FVector2D(3000.0, 1000.0), 30.f, 24, true), 0);

	// Rundreise
	TArray<uint8> Raw;
	{
		FMemoryWriter Writer(Raw, true);
		FObjectAndNameAsStringProxyArchive Archive(Writer, true);
		World->Serialize(Archive);
	}
	UMilWorldDescription* Back = NewObject<UMilWorldDescription>();
	FGCObjectScopeGuard GuardBack(Back);
	{
		FMemoryReader Reader(Raw, true);
		FObjectAndNameAsStringProxyArchive Archive(Reader, true);
		Back->Serialize(Archive);
	}
	if (TestEqual(TEXT("Rundreise: Befestigungen"), Back->Fortifications.Num(), 2) && TestEqual(TEXT("Rundreise: Minenfelder"), Back->Minefields.Num(), 1))
	{
		const FMilWorldFortification& Line = Back->Fortifications[0];
		TestTrue(TEXT("Rundreise: Graben ist Linie mit 3 Punkten, Seite 0, Front gedreht"), Line.IsLine() && Line.Points.Num() == 3 && Line.Side == 0 && Line.bFlip);
		TestTrue(TEXT("Rundreise: Grabendefinition"), Line.Definition.ToSoftObjectPath() == FSoftObjectPath(Trench));
		const FMilWorldFortification& Single = Back->Fortifications[1];
		TestTrue(TEXT("Rundreise: Bunker einzeln, Seite 1, 45 Grad"), !Single.IsLine() && Single.Side == 1 && FMath::IsNearlyEqual(Single.Yaw, 45.f));
		const FMilWorldMinefield& Field = Back->Minefields[0];
		TestTrue(TEXT("Rundreise: Minenfeld"), Field.Side == 1 && Field.Mines == 24 && Field.bAntiPersonnel && FMath::IsNearlyEqual(Field.Yaw, 30.f)
			&& Field.HalfExtent.Equals(FVector2D(3000.0, 1000.0), 1.0));
	}
	// Vorschau zeichnet ohne Fehler
	TArray<FColor> Pixels;
	int32 SizeY = 0;
	MilSim::WorldPreview::Render(*Back, 512, Pixels, SizeY);
	TestTrue(TEXT("Vorschau mit Befestigungen"), Pixels.Num() == 512 * SizeY);
	// Spieltest 2026-11-15 ("zeichnen klappt nicht"): die Befestigungen muessen im Bild zu sehen sein - Blau (Graben)
	// und Rot (Bunker, Minenfeld) in Seitenfarbe
	int32 BluePixels = 0, RedPixels = 0;
	for (const FColor& Pixel : Pixels)
	{
		BluePixels += Pixel == FColor(90, 140, 255) ? 1 : 0;
		RedPixels += Pixel == FColor(255, 90, 70) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Vorschau: %d blaue, %d rote Bildpunkte der Befestigungen"), BluePixels, RedPixels));
	TestTrue(TEXT("Graben (Blau) im Bild"), BluePixels >= 10);
	TestTrue(TEXT("Bunker und Minenfeld (Rot) im Bild"), RedPixels >= 10);

	// Entfernen: neben der Grabenlinie (Mitte des zweiten Abschnitts, 5 m daneben), dann im Minenfeld, dann nichts
	TestTrue(TEXT("Graben neben der Linie entfernt"), World->RemoveFortificationAt(C + FVector2D(4500.0, 1000.0), 2000.f));
	TestEqual(TEXT("ein Bauwerk uebrig (Bunker)"), World->Fortifications.Num(), 1);
	TestTrue(TEXT("Minenfeld (gedreht) entfernt"), World->RemoveFortificationAt(C + FVector2D(0.0, -20000.0) + FVector2D(2500.0, 0.0).GetRotated(30.0), 100.f));
	TestEqual(TEXT("kein Minenfeld uebrig"), World->Minefields.Num(), 0);
	TestFalse(TEXT("weit weg nichts"), World->RemoveFortificationAt(C + FVector2D(-50000.0, 0.0), 2000.f));

	// Alte Karte: vor KE-M3 gespeichert, laedt ohne die neuen Listen
	const UMilWorldDescription* Old = LoadObject<UMilWorldDescription>(nullptr, TEXT("/Game/MilSim/Data/Worlds/DA_World_Valley.DA_World_Valley"));
	if (TestNotNull(TEXT("alte Karte geladen"), Old))
	{
		TestTrue(TEXT("alte Karte: Gelaende da, keine Befestigungen"), Old->HeightField.IsValid() && Old->Fortifications.IsEmpty() && Old->Minefields.IsEmpty());
	}
	return true;
}


// KE-M5: vorbereitete Stellungen. Gleiche Stufe und gleicher Startwert ergeben dieselbe Anlage, ein anderer Startwert
// eine andere; alles liegt im eigenen Aufstellungsraum, der Graben vor der Raummitte (zum Feind), die Stufen bringen
// die zugesagte Zahl Bauwerke.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMapEditorPreparedTest, "MilSim.Core.MapEditor.Prepared",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMapEditorPreparedTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Prepared;
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/DA_Structure_%s.DA_Structure_%s"), Name, Name));
	};
	FKit Kit;
	Kit.Trench = Load(TEXT("TrenchShallow"));
	Kit.FightPosition = Load(TEXT("FightPosRifleWood"));
	Kit.Dugout = Load(TEXT("Dugout"));
	Kit.Obstacle = Load(TEXT("Wire"));
	if (!TestTrue(TEXT("Baukasten geladen"), Kit.Trench && Kit.FightPosition && Kit.Dugout && Kit.Obstacle))
	{
		return false;
	}
	const FVector2D Center(50000.0, -20000.0);
	const FVector2D Half(15000.0, 25000.0);	// 150 m tief, 250 m breit
	for (const float Facing : { 0.f, 90.f, 217.f })
	{
		const FVector2D Forward = FVector2D(1.0, 0.0).GetRotated(Facing);
		for (int32 Level = 0; Level <= 3; ++Level)
		{
			const FCounts Counts = CountsFor(Level);
			TArray<FMilWorldFortification> A, B, C;
			Generate(Center, Half, Facing, Level, 42, 1, Kit, A);
			Generate(Center, Half, Facing, Level, 42, 1, Kit, B);
			Generate(Center, Half, Facing, Level, 43, 1, Kit, C);
			const FString Name = FString::Printf(TEXT("Stufe %d, Front %.0f Grad"), Level, Facing);
			const int32 Expected = Level == 0 ? 0 : 1 + Counts.FightPositions + Counts.Dugouts + (Counts.bObstacle ? 1 : 0);
			TestEqual(*(Name + TEXT(": Zahl der Anlagen")), A.Num(), Expected);
			bool bSame = A.Num() == B.Num(), bDifferent = false, bInside = true, bSide = true;
			for (int32 k = 0; k < A.Num(); ++k)
			{
				bSide &= A[k].Side == 1;
				for (int32 p = 0; p < A[k].Points.Num(); ++p)
				{
					bSame &= B.IsValidIndex(k) && B[k].Points.IsValidIndex(p) && B[k].Points[p].Equals(A[k].Points[p], 0.01);
					bDifferent |= !C.IsValidIndex(k) || !C[k].Points.IsValidIndex(p) || !C[k].Points[p].Equals(A[k].Points[p], 1.0);
					const FVector2D Local = (A[k].Points[p] - Center).GetRotated(-Facing);
					bInside &= FMath::Abs(Local.X) <= Half.X && FMath::Abs(Local.Y) <= Half.Y;
				}
			}
			TestTrue(*(Name + TEXT(": gleicher Startwert -> gleiche Anlage")), bSame);
			TestTrue(*(Name + TEXT(": nur im eigenen Raum")), bInside);
			TestTrue(*(Name + TEXT(": Seite Rot")), bSide);
			if (Level > 0)
			{
				TestTrue(*(Name + TEXT(": anderer Startwert -> andere Anlage")), bDifferent);
				const FMilWorldFortification& Trench = A[0];
				TestTrue(*(Name + TEXT(": Graben als Linie")), Trench.IsLine() && Trench.Definition.Get() == Kit.Trench);
				const FVector2D Mid = (Trench.Points[0] + Trench.Points.Last()) * 0.5;
				TestTrue(*(Name + TEXT(": Graben vor der Raummitte")), FVector2D::DotProduct(Mid - Center, Forward) > Half.X * 0.3);
				const double Length = FVector2D::Distance(Trench.Points[0], Trench.Points.Last());
				TestTrue(*FString::Printf(TEXT("%s: Grabenlaenge %.0f m"), *Name, Length / 100.0), FMath::IsNearlyEqual(Length, static_cast<double>(Counts.TrenchLengthCm), 1.0));
			}
		}
	}
	// Schmaler Raum: der Graben wird kuerzer, bleibt im Raum
	TArray<FMilWorldFortification> Narrow;
	Generate(Center, FVector2D(5000.0, 3000.0), 0.f, 3, 1, 0, Kit, Narrow);
	if (TestTrue(TEXT("schmaler Raum: Anlage da"), !Narrow.IsEmpty()))
	{
		TestTrue(TEXT("schmaler Raum: Graben hoechstens Raumbreite"), FVector2D::Distance(Narrow[0].Points[0], Narrow[0].Points.Last()) <= 6000.0 + 1.0);
	}
	return true;
}


// Spieltest 2026-11-15: im Editor gezogene Graeben hatten falsche Uebergaenge. Eine gezogene Linie (Zittern, kurze
// Strecken, Rueckwaertsknick) wird vereinfacht: Anfang und Ende bleiben, keine Strecke kuerzer als MinEdge, kein Knick
// spitzer als 100 Grad. Die Front steht links bzw. rechts der Zeichnung, weg vom eigenen Raum.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMapEditorLineTest, "MilSim.Core.MapEditor.LineSimplify",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMapEditorLineTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Line;
	// Gerade 60 m nach Osten mit Mauszittern (+-1 m) alle 2 m, dazu ein Rueckwaertsknick bei 40 m
	TArray<FVector2D> Points;
	FRandomStream Random(7);
	for (int32 k = 0; k <= 30; ++k)
	{
		Points.Add(FVector2D(k * 200.0, Random.FRandRange(-100.f, 100.f)));
		if (k == 20)
		{
			Points.Add(FVector2D(k * 200.0 - 300.0, 50.0));	// zurueck
		}
	}
	const FVector2D First = Points[0], Last = Points.Last();
	Simplify(Points, 200.0, 800.0);
	AddInfo(FString::Printf(TEXT("Linie: %d Punkte nach der Vereinfachung"), Points.Num()));
	TestTrue(TEXT("Anfang und Ende bleiben"), Points.Num() >= 2 && Points[0].Equals(First, 0.1) && Points.Last().Equals(Last, 0.1));
	TestTrue(TEXT("Zittern geglaettet (hoechstens 3 Punkte)"), Points.Num() <= 3);
	for (int32 i = 1; i < Points.Num(); ++i)
	{
		TestTrue(TEXT("keine Strecke unter 8 m"), FVector2D::Distance(Points[i - 1], Points[i]) >= 800.0 || Points.Num() == 2);
	}
	for (int32 i = 1; i + 1 < Points.Num(); ++i)
	{
		const double Cos = FVector2D::DotProduct((Points[i] - Points[i - 1]).GetSafeNormal(), (Points[i + 1] - Points[i]).GetSafeNormal());
		TestTrue(TEXT("kein spitzer Knick"), Cos >= FMath::Cos(FMath::DegreesToRadians(100.0)));
	}
	// Ein echter rechter Winkel (L-Form, je 40 m) bleibt
	TArray<FVector2D> L = { FVector2D(0, 0), FVector2D(2000, 0), FVector2D(4000, 0), FVector2D(4000, 2000), FVector2D(4000, 4000) };
	Simplify(L, 200.0, 800.0);
	TestTrue(TEXT("rechter Winkel bleibt (3 Punkte)"), L.Num() == 3 && L[1].Equals(FVector2D(4000, 0), 0.1));

	// Front: Linie nach Osten, eigener Raum im Sueden (Y < 0) -> Front links (Norden, +Y); Raum im Norden -> rechts
	const TArray<FVector2D> East = { FVector2D(0, 0), FVector2D(5000, 0) };
	TestEqual(TEXT("Raum im Sueden: Front links (+Y)"), FrontSide(East, FVector2D(2500, -10000), false), 1);
	TestEqual(TEXT("Raum im Norden: Front rechts"), FrontSide(East, FVector2D(2500, 10000), false), -1);
	TestEqual(TEXT("umgedreht"), FrontSide(East, FVector2D(2500, -10000), true), -1);
	return true;
}

#endif
