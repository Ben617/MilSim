#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"
#include "MilEngineeringSubsystem.h"
#include "MilGraphicsProbeSubsystem.h"
#include "MilRtsCameraPawn.h"
#include "MilTerrainActor.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Zickzack wie im Bild des Benutzers (drei Knicke), um Focus; Front nach +Y (Bautrupp steht suedlich)
	TArray<FVector> ZigZag(const FVector& Focus)
	{
		return { Focus + FVector(-2000.f, 0.f, 0.f), Focus + FVector(-800.f, 0.f, 0.f), Focus + FVector(0.f, 700.f, 0.f),
			Focus + FVector(900.f, 700.f, 0.f), Focus + FVector(1800.f, 0.f, 0.f) };
	}
}

// FW-M1: Ein fertig gesetzter Graben auf der Talkarte schneidet das Gelaende ueber seiner Grube aus (Grabmaske), nicht
// aber unter Brust- und Rueckenwehr; jeder Abschnitt und jedes Eckstueck meldet eine Grube an.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchDigTest, "MilSim.Game.Integration.TrenchDig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchDigTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		AMilTerrainActor* Terrain = WorldSubsystem ? WorldSubsystem->GetTerrain() : nullptr;
		if (!Description || !Terrain || !Engineering)
		{
			return false;
		}
		const UMilStructureDefinition* Deep = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchDeep"), false));
		if (!TestNotNull(TEXT("tiefer Graben"), Deep))
		{
			return true;
		}
		const FVector2D C = Description->Center + FVector2D(3000.f, -2000.f);
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		const int32 DigsBefore = Terrain->NumDigs();
		TArray<FMilLineSegment> Plan;
		Engineering->PlanStructureLine(*Deep, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false, Plan);
		const int32 Placed = Engineering->PlaceFinishedLine(*Deep, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false,
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")));
		TestEqual(TEXT("alle Abschnitte gesetzt"), Placed, Plan.Num());
		TestEqual(TEXT("je Abschnitt eine Grube"), Terrain->NumDigs() - DigsBefore, Placed);
		TestTrue(TEXT("Kacheln mit Maske"), Terrain->NumDigTiles() >= 1);
		int32 Cut = 0, Kept = 0;
		for (const FMilLineSegment& Segment : Plan)
		{
			const FVector Front = FRotator(0.f, Segment.Yaw, 0.f).Vector();
			Cut += Terrain->DigMaskAt(FVector2D(Segment.Location)) > 0.9f ? 1 : 0;
			// 1,3 m vor der Achse liegt die Brustwehr auf dem Gelaende: dort bleibt das Gelaende
			Kept += Terrain->DigMaskAt(FVector2D(Segment.Location + Front * 130.f)) < 0.1f ? 1 : 0;
		}
		TestEqual(TEXT("Gelaende ueber jeder Grube ausgeschnitten"), Cut, Plan.Num());
		TestEqual(TEXT("Gelaende unter der Brustwehr bleibt"), Kept, Plan.Num());
		return true;
	}));
	return true;
}

// FW-M1: Bilder des flachen und tiefen Grabens auf der Talkarte (nur mit Rendering, Scripts/run_gfx.sh "MilSimPerf.Fw")
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchShotsTest, "MilSimPerf.Fw.Trenches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchShotsTest::RunTest(const FString& Parameters)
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
	struct FView { FString Name; int32 Line; float Yaw; float Pitch; float Distance; };
	struct FState
	{
		TArray<FView> Views;
		int32 View = -1;
		int32 Phase = 0;
		double Since = 0.0;
		FVector Focus[2];
		bool bCaptured = false;
		TArray<FColor> Bitmap;
		int32 Width = 0, Height = 0;
		FDelegateHandle Handle;
	};
	TSharedRef<FState> State = MakeShared<FState>();
	State->Views = {
		{ TEXT("Flach_Ueberblick"), 0, 200.f, -40.f, 4500.f },
		{ TEXT("Flach_Nah"), 0, 230.f, -30.f, 1400.f },
		{ TEXT("Tief_Ueberblick"), 1, 200.f, -40.f, 4500.f },
		{ TEXT("Tief_Nah"), 1, 230.f, -30.f, 1400.f },
		{ TEXT("Tief_Ecke"), 1, 160.f, -55.f, 900.f },
		{ TEXT("Tief_Flach_von_vorn"), 1, 90.f, -12.f, 2500.f },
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
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Camera || !Description || !WorldSubsystem->GetTerrain() || !Engineering)
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		if (State->View < 0)
		{
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (AHUD* Hud = Controller->GetHUD())
			{
				Hud->bShowHUD = false;
			}
			const TCHAR* Tags[2] = { TEXT("MilSim.Structure.TrenchShallow"), TEXT("MilSim.Structure.TrenchDeep") };
			for (int32 l = 0; l < 2; ++l)
			{
				const FVector2D C = Description->Center + FVector2D(3000.f, -2000.f + l * 5000.f);
				FVector& Focus = State->Focus[l];
				Focus = FVector(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
				FHitResult Hit;
				if (World->LineTraceSingleByChannel(Hit, FVector(C.X, C.Y, 500000.f), FVector(C.X, C.Y, -500000.f), ECC_Visibility))
				{
					Focus.Z = Hit.ImpactPoint.Z;
				}
				if (const UMilStructureDefinition* Def = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(Tags[l], false)))
				{
					Engineering->PlaceFinishedLine(*Def, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false,
						FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")));
				}
			}
			State->View = 0;
			State->Phase = 0;
			State->Since = Now;
			return false;
		}
		if (State->View >= State->Views.Num())
		{
			UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
			AddInfo(FString::Printf(TEXT("%d Bilder: %s/Fw_*.png"), State->Views.Num(), *Folder));
			return true;
		}
		const FView& View = State->Views[State->View];
		if (State->Phase == 0)
		{
			Camera->FocusOn(State->Focus[View.Line]);
			Camera->SetViewAngles(View.Yaw, View.Pitch);
			Camera->SetZoomDistance(View.Distance);
			State->Phase = 1;
			State->Since = Now;
			return false;
		}
		if (State->Phase == 1)
		{
			if (Now - State->Since < (State->View == 0 ? 12.0 : 3.0))
			{
				return false;
			}
			State->bCaptured = false;
			FScreenshotRequest::RequestScreenshot(false);
			State->Phase = 2;
			State->Since = Now;
			return false;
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
		FFileHelper::SaveArrayToFile(Png, *(Folder / FString::Printf(TEXT("Fw_%d_%s.png"), State->View, *View.Name)));
		++State->View;
		State->Phase = 0;
		return false;
	}));
	return true;
}

#endif
