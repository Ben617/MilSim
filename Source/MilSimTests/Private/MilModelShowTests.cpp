#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"
#include "MilGraphicsProbeSubsystem.h"
#include "MilStudioActor.h"
#include "MilVehicleRepresentation.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilModelShow
{
	// Schauen aus Scripts/Python/create_model_shows.py: Karte, erwartete Zahl (Zeilen in models.csv), Wasser
	struct FShow
	{
		const TCHAR* Map;
		const TCHAR* Prefix;
		int32 Expected;
		bool bWater;
	};
	const FShow Shows[] = {
		{ TEXT("/Game/MilSim/Maps/L_FM_Naval"), TEXT("Naval"), 22, true },	// layout = ship
		{ TEXT("/Game/MilSim/Maps/L_FM_Air"), TEXT("Air"), 23, false },		// layout = plane, heli
	};

	const FShow* Find(const FString& Name)
	{
		for (const FShow& Show : Shows)
		{
			if (Name == Show.Prefix)
			{
				return &Show;
			}
		}
		return nullptr;
	}
}

// Modellschauen (Kapitel FM): alle Modelle stehen als Modell in der Reihe; Schiffe liegen mit dem Tiefgang im Wasser
// (Unterkante unter der Wasserlinie auf Hoehe 0), Luftfahrzeuge stehen auf dem Boden (nicht darin versunken).
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilModelShowTest, "MilSim.Game.ModelShow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FMilModelShowTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const MilModelShow::FShow& Show : MilModelShow::Shows)
	{
		OutBeautifiedNames.Add(Show.Prefix);
		OutTestCommands.Add(Show.Prefix);
	}
}

bool FMilModelShowTest::RunTest(const FString& Parameters)
{
	const MilModelShow::FShow* Show = MilModelShow::Find(Parameters);
	if (!TestNotNull(TEXT("Schau bekannt"), Show) || !TestTrue(TEXT("Karte geoeffnet"), AutomationOpenMap(Show->Map)))
	{
		return false;
	}
	const double Start = FPlatformTime::Seconds();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Start, Show]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		AMilStudioActor* Studio = AMilStudioActor::Find(World);
		if (!Studio || !Studio->IsBuilt())
		{
			if (FPlatformTime::Seconds() - Start > 30.0)
			{
				AddError(TEXT("Schau nicht aufgebaut"));
				return true;
			}
			return false;
		}
		TestEqual(TEXT("alle Modelle aufgestellt"), Studio->NumVehicles(), Show->Expected);
		int32 WithModel = 0;
		int32 Placed = 0;
		for (const AMilVehicleRepresentationActor* Vehicle : Studio->GetVehicles())
		{
			if (!Vehicle || !Vehicle->UsesModel())
			{
				continue;
			}
			++WithModel;
			// Unterkante der sichtbaren Teile (der unsichtbare Klickkoerper zaehlt nicht)
			float Bottom = TNumericLimits<float>::Max();
			Vehicle->ForEachComponent<UPrimitiveComponent>(false, [&Bottom](const UPrimitiveComponent* Part)
			{
				if (Part->IsVisible() && Part->IsRegistered())
				{
					Bottom = FMath::Min(Bottom, float(Part->Bounds.Origin.Z - Part->Bounds.BoxExtent.Z));
				}
			});
			const bool bOk = Show->bWater ? Bottom < -1.f : FMath::Abs(Bottom) < 10.f;
			if (bOk)
			{
				++Placed;
			}
			else
			{
				AddWarning(FString::Printf(TEXT("%s: Unterkante %.0f cm"), *Vehicle->GetName(), Bottom));
			}
		}
		TestEqual(TEXT("alle als Modell"), WithModel, Studio->NumVehicles());
		TestEqual(Show->bWater ? TEXT("alle mit Tiefgang im Wasser") : TEXT("alle auf dem Boden"), Placed, WithModel);
		return true;
	}));
	return true;
}

// Bilder der Modellschauen MIT Rendering (Aufruf: sh Scripts/run_gfx.sh "MilSimPerf.ModelShow"): je Blick ein Bild
// nach Saved/Studio/<Schau>_<nn>_<Blick>.png, Lichtlage Mittag. Ohne Rendering uebersprungen.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilModelShowShotsTest, "MilSimPerf.ModelShow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilModelShowShotsTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const MilModelShow::FShow& Show : MilModelShow::Shows)
	{
		OutBeautifiedNames.Add(Show.Prefix);
		OutTestCommands.Add(Show.Prefix);
	}
}

bool FMilModelShowShotsTest::RunTest(const FString& Parameters)
{
	const MilModelShow::FShow* Show = MilModelShow::Find(Parameters);
	if (!TestNotNull(TEXT("Schau bekannt"), Show))
	{
		return false;
	}
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es keine Bilder - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	if (!TestTrue(TEXT("Karte geoeffnet"), AutomationOpenMap(Show->Map)))
	{
		return false;
	}
	struct FState
	{
		int32 View = 0;
		int32 Phase = 0;
		double Since = 0.0;
		bool bCaptured = false;
		TArray<FColor> Bitmap;
		int32 Width = 0;
		int32 Height = 0;
		FDelegateHandle Handle;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Studio");
	IFileManager::Get().MakeDirectory(*Folder, true);
	State->Handle = UGameViewportClient::OnScreenshotCaptured().AddLambda([State](int32 InWidth, int32 InHeight, const TArray<FColor>& Colors)
	{
		State->Bitmap = Colors;
		State->Width = InWidth;
		State->Height = InHeight;
		State->bCaptured = true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Folder, Show]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		AMilStudioActor* Studio = AMilStudioActor::Find(World);
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		if (!Studio || !Controller || !Studio->IsBuilt())
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		if (State->View >= Studio->Views.Num())
		{
			UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
			AddInfo(FString::Printf(TEXT("%d Bilder: %s/%s_*.png"), Studio->Views.Num(), *Folder, Show->Prefix));
			return true;
		}
		switch (State->Phase)
		{
		case 0:
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (AHUD* Hud = Controller->GetHUD())
			{
				Hud->bShowHUD = false;
			}
			Studio->ApplyLight(0);
			Studio->ApplyView(State->View);
			State->Since = Now;
			State->Phase = 1;
			return false;
		case 1:
			// Einschwingen; das erste Bild wartet laenger (Shader)
			if (Now - State->Since < (State->View == 0 ? 20.0 : 4.0))
			{
				return false;
			}
			State->bCaptured = false;
			FScreenshotRequest::RequestScreenshot(false);
			State->Since = Now;
			State->Phase = 2;
			return false;
		default:
			break;
		}
		if (!State->bCaptured)
		{
			if (Now - State->Since > 20.0)
			{
				AddError(TEXT("Kein Bild erhalten"));
				UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
				return true;
			}
			return false;
		}
		const FString Name = FString::Printf(TEXT("%s_%02d_%s.png"), Show->Prefix, State->View, *Studio->Views[State->View].Name.Replace(TEXT(" "), TEXT("")));
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(State->Width, State->Height, TArrayView64<const FColor>(State->Bitmap.GetData(), State->Bitmap.Num()), Png);
		FFileHelper::SaveArrayToFile(Png, *(Folder / Name));
		++State->View;
		State->Phase = 0;
		return false;
	}));
	return true;
}

#endif
