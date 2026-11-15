#include "Misc/AutomationTest.h"
#include "UObject/GCObjectScopeGuard.h"
#include "GameplayTagContainer.h"
#include "MilWorldDescription.h"
#include "MilWorldPreview.h"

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
		TestEqual(*(Name + TEXT(": Seitenverhaeltnis wie die Karte")), static_cast<double>(SizeX) / SizeY, static_cast<double>(Case.X) / Case.Y, 0.01);
		for (const FVector2D Pixel : { FVector2D(0, 0), FVector2D(SizeX - 1, SizeY - 1), FVector2D(SizeX * 0.3, SizeY * 0.7) })
		{
			const FVector2D Back = MilSim::WorldPreview::WorldToImage(*World, SizeX, SizeY, MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, Pixel));
			TestTrue(*FString::Printf(TEXT("%s: Bild -> Welt -> Bild (%s)"), *Name, *Pixel.ToString()), Back.Equals(Pixel, 0.01));
		}
		// Norden oben: obere Bildkante = groesstes Y der Welt
		const FVector2D Top = MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, FVector2D(0, 0));
		const FVector2D Bottom = MilSim::WorldPreview::ImageToWorld(*World, SizeX, SizeY, FVector2D(0, SizeY - 1));
		TestTrue(*(Name + TEXT(": Norden oben")), Top.Y > Bottom.Y);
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

#endif
