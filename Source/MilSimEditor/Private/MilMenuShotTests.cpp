#include "Misc/AutomationTest.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "TextureResource.h"
#include "MilForceSelectModel.h"
#include "MilScenarioSetup.h"
#include "MilSimSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

// Bildlauf (Spieltest 2026-11-15: "bei der Auswahl der Einheiten fehlt mir das Menue, wo ich das Land auswaehlen
// kann"): die Einheitenauswahl wird ausserhalb des Bildschirms in ein Bild gezeichnet (FWidgetRenderer), damit sich
// pruefen laesst, was der Spieler sieht. Nur mit Rendering: sh Scripts/run_gfx.sh "MilSimPerf.Menu.ForceSelectShot"
// Bilder: Saved/Shots/Menu_ForceSelect_<Seite>.png
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMenuForceSelectShotTest, "MilSimPerf.Menu.ForceSelectShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMenuForceSelectShotTest::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddWarning(TEXT("ohne Rendering (NullRHI) - kein Bild"));
		return true;
	}
	static FMilScenarioSetup Setup;
	Setup = FMilScenarioSetup::MakeDefault(GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString());
	Setup.Sides[0].Nation = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany"), false);
	const FVector2D Size(1600.0, 900.0);
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Shots");
	for (int32 Side = 0; Side < 2; ++Side)
	{
		TSharedRef<SWidget> Widget = MakeForceSelectWidget(&Setup, Side);
		FWidgetRenderer Renderer(true, false);
		UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, true);
		Target->ClearColor = FLinearColor(0.04f, 0.05f, 0.06f, 1.f);
		Target->AddToRoot();
		// Erst in ein Aufwaerm-Ziel zeichnen (Knopfflaechen kennen ihre Breite erst nach dem ersten Bild), dann in ein
		// frisches Ziel - zweimal in dasselbe ergab Doppelbilder
		UTextureRenderTarget2D* Warmup = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, true);
		Warmup->AddToRoot();
		Renderer.DrawWidget(Warmup, Widget, Size, 0.016f);
		Renderer.DrawWidget(Warmup, Widget, Size, 0.016f);
		Renderer.DrawWidget(Target, Widget, Size, 0.016f);
		Warmup->RemoveFromRoot();
		FlushRenderingCommands();
		TArray<FColor> Pixels;
		if (FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource(); Resource && Resource->ReadPixels(Pixels))
		{
			for (FColor& Pixel : Pixels)
			{
				Pixel.A = 255;
			}
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(static_cast<int32>(Size.X), static_cast<int32>(Size.Y), TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			const FString Path = Folder / FString::Printf(TEXT("Menu_ForceSelect_%d.png"), Side);
			TestTrue(*FString::Printf(TEXT("Bild gespeichert: %s"), *Path), FFileHelper::SaveArrayToFile(Png, *Path));
		}
		else
		{
			AddError(TEXT("Bild nicht lesbar"));
		}
		Target->RemoveFromRoot();
	}
	return true;
}

#endif
