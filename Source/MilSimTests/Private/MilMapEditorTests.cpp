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

#endif
