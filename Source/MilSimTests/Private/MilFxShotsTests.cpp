#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"
#include "MilFxSubsystem.h"
#include "MilGraphicsProbeSubsystem.h"
#include "MilRtsCameraPawn.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel FX: Bilder der Effekte (nur mit Rendering, Scripts/run_gfx.sh "MilSimPerf.Fx.Shots"). Je Bild wird ein Effekt
// vor der Kamera ausgeloest - kurze Effekte in Zeitlupe, laufende (Brand, Nebel) fortlaufend - und nach der Wartezeit
// aufgenommen. Ablage: Saved/Studio/Fx_<n>_<Name>.png
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFxShotsTest, "MilSimPerf.Fx.Shots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFxShotsTest::RunTest(const FString& Parameters)
{
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es keine Bilder - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	if (!TestTrue(TEXT("Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	// Name, Effekt, Groesse, Richtung, Hoehe ueber Grund (cm), Zeitlupe, Wartezeit (s), laufend nachloesen
	struct FShot { FString Name; FName Key; float Scale; FVector Direction; float Height; float Dilation; double Wait; bool bContinuous; FName Extra; };
	struct FState
	{
		TArray<FShot> Shots;
		int32 Shot = 0;
		int32 Phase = -1;
		double Since = 0.0;
		bool bCaptured = false;
		TArray<FColor> Bitmap;
		int32 Width = 0, Height = 0;
		FDelegateHandle Handle;
		FVector Focus = FVector::ZeroVector;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	State->Shots = {
		{ TEXT("Explosion"), TEXT("Explosion.Ground"), 1.5f, FVector::UpVector, 0.f, 0.03f, 6.0, false, NAME_None },
		{ TEXT("Explosion_Rauch"), TEXT("Explosion.Ground"), 1.5f, FVector::UpVector, 0.f, 1.f, 2.5, false, NAME_None },
		{ TEXT("Kanone"), TEXT("Muzzle.Cannon"), 1.f, FVector(0.f, 1.f, 0.05f), 250.f, 0.02f, 3.0, false, TEXT("Tracer.Cannon") },
		{ TEXT("MG_Einschlaege"), TEXT("Muzzle.MG"), 1.f, FVector(0.f, 1.f, 0.f), 120.f, 1.0f, 3.0, true, TEXT("Impact.Dirt") },
		{ TEXT("Treffer_Fahrzeug"), TEXT("Impact.Vehicle"), 3.f, FVector(-1.f, 0.f, 0.5f), 150.f, 0.05f, 3.0, false, NAME_None },
		{ TEXT("Brand"), TEXT("Fire.Building"), 1.5f, FVector::UpVector, 0.f, 1.f, 8.0, true, NAME_None },
		{ TEXT("Wrackbrand"), TEXT("Fire.Vehicle"), 1.f, FVector::UpVector, 0.f, 1.f, 8.0, true, NAME_None },
		{ TEXT("Nebel"), TEXT("Smoke.Cloud"), 1.5f, FVector::UpVector, 150.f, 1.f, 8.0, true, NAME_None },
	};
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Studio");
	IFileManager::Get().MakeDirectory(*Folder, true);
	State->Handle = UGameViewportClient::OnScreenshotCaptured().AddLambda([State](int32 W, int32 H, const TArray<FColor>& Colors)
	{
		State->Bitmap = Colors;
		State->Width = W;
		State->Height = H;
		State->bCaptured = true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Folder]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
		UMilFxSubsystem* Fx = World ? World->GetSubsystem<UMilFxSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Camera || !Description || !WorldSubsystem->GetTerrain() || !Fx)
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		if (State->Phase < 0)
		{
			if (!TestTrue(TEXT("Effektkatalog geladen"), Fx->IsActive()))
			{
				return true;
			}
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (AHUD* Hud = Controller->GetHUD())
			{
				Hud->bShowHUD = false;
			}
			// Mitte der Karte, etwas versetzt (offenes Gelaende)
			const FVector2D C = Description->Center + FVector2D(3000.f, -2000.f);
			State->Focus = FVector(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
			// Boden, wie er gezeichnet ist (Strahl von oben); die Beschreibung kann davon abweichen
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, FVector(C.X, C.Y, 500000.f), FVector(C.X, C.Y, -500000.f), ECC_Visibility))
			{
				AddInfo(FString::Printf(TEXT("Boden: Beschreibung %.0f cm, Strahl %.0f cm"), State->Focus.Z, Hit.ImpactPoint.Z));
				State->Focus.Z = Hit.ImpactPoint.Z;
			}
			Camera->FocusOn(State->Focus);
			Camera->SetViewAngles(0.f, -12.f);
			Camera->SetZoomDistance(3500.f);
			State->Since = Now;
			State->Phase = 0;
			return false;
		}
		if (State->Shot >= State->Shots.Num())
		{
			World->GetWorldSettings()->SetTimeDilation(1.f);
			UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
			AddInfo(FString::Printf(TEXT("%d Bilder: %s/Fx_*.png"), State->Shots.Num(), *Folder));
			return true;
		}
		const FShot& Shot = State->Shots[State->Shot];
		const FVector At = State->Focus + FVector(0.f, -600.f, Shot.Height);
		auto Trigger = [&]()
		{
			Fx->Play(Shot.Key, At, Shot.Direction, Shot.Scale);
			if (Shot.Extra == TEXT("Tracer.Cannon"))
			{
				Fx->PlayTracer(Shot.Extra, At, Shot.Direction.GetSafeNormal() * 160000.f, 1.f);
			}
			else if (Shot.Extra == TEXT("Impact.Dirt"))
			{
				// Garbe: Leuchtspur und Einschlaege 20 m vor der Muendung
				const FVector Hit = State->Focus + FVector(FMath::FRandRange(-150.f, 150.f), 1400.f + FMath::FRandRange(-200.f, 200.f), 0.f);
				Fx->PlayTracer(TEXT("Tracer.MG"), At, (Hit - At).GetSafeNormal() * 85000.f, static_cast<float>(FVector::Dist(At, Hit)) / 85000.f);
				Fx->Play(Shot.Extra, Hit, FVector(0.f, -0.5f, 1.f).GetSafeNormal(), 1.f);
			}
		};
		switch (State->Phase)
		{
		case 0:
			// erstes Bild: Gelaende und Schatten laden lassen
			if (Now - State->Since < (State->Shot == 0 ? 12.0 : 2.0))
			{
				return false;
			}
			Fx->Advance(60.f);	// vorherige Effekte loeschen
			Camera->FocusOn(State->Focus);
			Camera->SetViewAngles(0.f, -12.f);
			Camera->SetZoomDistance(3500.f);
			World->GetWorldSettings()->SetTimeDilation(Shot.Dilation);
			Trigger();
			State->Since = Now;
			State->Phase = 1;
			return false;
		case 1:
			if (Shot.bContinuous && FMath::FRand() < 0.35f)
			{
				Trigger();
			}
			if (Now - State->Since < Shot.Wait * (Shot.Dilation < 0.5f ? 0.25 : 1.0))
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
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(State->Width, State->Height, TArrayView64<const FColor>(State->Bitmap.GetData(), State->Bitmap.Num()), Png);
		FFileHelper::SaveArrayToFile(Png, *(Folder / FString::Printf(TEXT("Fx_%d_%s.png"), State->Shot, *Shot.Name)));
		AddInfo(FString::Printf(TEXT("%s: %d leuchtende, %d deckende, %d Truemmer"), *Shot.Name, Fx->GetPool().NumIn(EMilFxLayer::Additive),
			Fx->GetPool().NumIn(EMilFxLayer::Translucent), Fx->GetPool().NumIn(EMilFxLayer::Debris)));
		++State->Shot;
		State->Phase = 0;
		return false;
	}));
	return true;
}

#endif
