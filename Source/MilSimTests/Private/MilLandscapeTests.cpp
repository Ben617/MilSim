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
#include "MilGraphicsProbeSubsystem.h"
#include "MilRtsCameraPawn.h"
#include "MilTerrainActor.h"
#include "MilStructure.h"
#include "MilTerrainLook.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilLandscapeTest
{
	// Naechster Punkt mit dem Untergrund Wanted (Spirale um die Kartenmitte), optional mit anderem Untergrund in Reichweite
	bool FindSpot(const UMilWorldDescription& World, const FGameplayTag& Wanted, const FGameplayTag& Near, float NearRange, FVector& Out)
	{
		const FVector2D Center = World.Center;
		for (float Radius = 0.f; Radius < 300000.f; Radius += 2500.f)
		{
			for (int32 a = 0; a < 24; ++a)
			{
				const FVector P(Center.X + Radius * FMath::Cos(a * UE_PI / 12.f), Center.Y + Radius * FMath::Sin(a * UE_PI / 12.f), 0.f);
				if (!World.Contains(P) || World.SurfaceAt(P) != Wanted)
				{
					continue;
				}
				bool bNear = !Near.IsValid();
				for (int32 k = 0; k < 8 && !bNear; ++k)
				{
					const FVector Q = P + FVector(FMath::Cos(k * UE_PI / 4.f), FMath::Sin(k * UE_PI / 4.f), 0.f) * NearRange;
					bNear = World.Contains(Q) && World.SurfaceAt(Q) == Near;
				}
				if (bNear)
				{
					Out = FVector(P.X, P.Y, World.HeightAt(P));
					return true;
				}
			}
		}
		return false;
	}
}

// Kapitel LA: Geländefarbe 2.0 und Wasserflaeche (rein bzw. auf der Talkarte)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTerrainLookTest, "MilSim.Core.TerrainLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTerrainLookTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::TerrainLook;
	const FGameplayTag Meadow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
	const FGameplayTag Field = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Field"));
	// Reproduzierbar
	const FVector2D P(123456.f, -98765.f);
	TestEqual(TEXT("gleicher Ort, gleiche Farbe"), ColorAt(Meadow, P, 1e9f, 1e9f), ColorAt(Meadow, P, 1e9f, 1e9f));
	// Rauschen in [0, 1] und stetig
	const float N0 = Noise(P, 1000.f, 1u), N1 = Noise(P + FVector2D(1.f, 0.f), 1000.f, 1u);
	TestTrue(TEXT("Rauschen im Bereich"), N0 >= 0.f && N0 <= 1.f);
	TestTrue(TEXT("Rauschen stetig"), FMath::Abs(N0 - N1) < 0.02f);
	// Wiese: Farbwechsel ueber grosse Strecken
	int32 Distinct = 0;
	FColor Last = ColorAt(Meadow, FVector2D::ZeroVector, 1e9f, 1e9f);
	for (int32 k = 1; k < 20; ++k)
	{
		const FColor C = ColorAt(Meadow, FVector2D(k * 7000.f, k * 3000.f), 1e9f, 1e9f);
		Distinct += (FMath::Abs(C.G - Last.G) > 4) ? 1 : 0;
		Last = C;
	}
	TestTrue(FString::Printf(TEXT("Wiese wechselt die Farbe (%d von 19)"), Distinct), Distinct >= 6);
	// Felder: mehrere Fruechte kommen vor
	TSet<int32> Crops;
	for (int32 k = 0; k < 60; ++k)
	{
		Crops.Add(FieldParcelAt(FVector2D(k * 13000.f, k * 7700.f)).Crop);
	}
	TestTrue(FString::Printf(TEXT("mindestens vier Fruechte (%d)"), Crops.Num()), Crops.Num() >= 4);
	// Ufer: nass und dunkler als dieselbe Wiese fern vom Wasser
	const FColor Dry = ColorAt(Meadow, P, 1e9f, 1e9f);
	const FColor Shore = ColorAt(Meadow, P, 200.f, 1e9f);
	TestTrue(TEXT("Ufer nass"), Shore.A > 150 && Dry.A == 0);
	TestTrue(TEXT("Ufer dunkler"), Shore.G < Dry.G);
	// Wasser: tief dunkler als flach, Fluss fliesst
	const FColor Shallow = WaterColor(20.f, true), Deep = WaterColor(400.f, false);
	TestTrue(TEXT("tiefes Wasser dunkler"), Deep.G < Shallow.G && Deep.R < Shallow.R);
	TestTrue(TEXT("Fluss fliesst, See steht"), Shallow.A == 255 && Deep.A == 0);
	(void)Field;
	return true;
}

// Wasserflaeche auf der Talkarte: Wo die Flaechenkarte Wasser hat, liegt ein Wasser-Netzteil
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLandscapeWaterTest, "MilSim.Game.LandscapeWater",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLandscapeWaterTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	const double Start = FPlatformTime::Seconds();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Start]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		AMilTerrainActor* Terrain = WorldSubsystem ? WorldSubsystem->GetTerrain() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Terrain || !Description)
		{
			if (FPlatformTime::Seconds() - Start > 60.0)
			{
				AddError(TEXT("Welt nicht aufgebaut"));
				return true;
			}
			return false;
		}
		FVector Water;
		const bool bHasWater = MilLandscapeTest::FindSpot(*Description, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water")), FGameplayTag(), 0.f, Water);
		if (!bHasWater)
		{
			AddWarning(TEXT("Talkarte ohne Wasser - nichts zu pruefen"));
			return true;
		}
		const int32 Triangles = Terrain->NumWaterTriangles();
		TestTrue(FString::Printf(TEXT("Wasserflaeche aufgebaut (%d Dreiecke)"), Triangles), Triangles > 0);
		return true;
	}));
	return true;
}

// Bilder der Landschaft MIT Rendering (Aufruf: sh Scripts/run_gfx.sh "MilSimPerf.Landscape"): Fluss mit Ufer, Feld,
// Wiese am Waldrand und Uebersicht nach Saved/Studio/Landscape_<Blick>.png. Ohne Rendering uebersprungen.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilLandscapeShotsTest, "MilSimPerf.Landscape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilLandscapeShotsTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	// Valley: Fluss, Feld, Wiese (Kapitel LA); Towns: die dichtesten Orte der erzeugten Welt (Kapitel OG)
	OutBeautifiedNames.Add(TEXT("Valley"));
	OutTestCommands.Add(TEXT("Valley"));
	OutBeautifiedNames.Add(TEXT("Towns"));
	OutTestCommands.Add(TEXT("Towns"));
}

bool FMilLandscapeShotsTest::RunTest(const FString& Parameters)
{
	const bool bTowns = Parameters == TEXT("Towns");
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es keine Bilder - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	if (!TestTrue(TEXT("Karte geoeffnet"), AutomationOpenMap(bTowns ? TEXT("/Game/MilSim/Maps/L_World_Generated") : TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	struct FView { FString Name; FVector Focus; float Distance; float Pitch; float Yaw; };
	struct FState
	{
		TArray<FView> Views;
		int32 View = 0;
		int32 Phase = -1;
		double Since = 0.0;
		bool bCaptured = false;
		TArray<FColor> Bitmap;
		int32 Width = 0, Height = 0;
		FDelegateHandle Handle;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Studio");
	IFileManager::Get().MakeDirectory(*Folder, true);
	State->Handle = UGameViewportClient::OnScreenshotCaptured().AddLambda([State](int32 W, int32 H, const TArray<FColor>& Colors)
	{
		State->Bitmap = Colors;
		State->Width = W;
		State->Height = H;
		State->bCaptured = true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Folder, bTowns]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Camera || !Description || !WorldSubsystem->GetTerrain())
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		if (State->Phase < 0)
		{
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (AHUD* Hud = Controller->GetHUD())
			{
				Hud->bShowHUD = false;
			}
			const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
			const FGameplayTag Field = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Field"));
			const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"));
			const FGameplayTag Meadow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
			FVector P;
			if (bTowns)
			{
				// Orte: Gebaeude (Bauwerke mit Plaetzen) zu Gruppen in 400 m zusammenfassen, die drei groessten zeigen
				TArray<FVector2D> Buildings;
				for (const FMilWorldStructure& Entry : Description->Structures)
				{
					const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
					if (Definition && !Definition->GetSlots().IsEmpty())
					{
						Buildings.Add(Entry.Location);
					}
				}
				TArray<TPair<int32, FVector2D>> Groups;
				for (const FVector2D& B : Buildings)
				{
					int32 Count = 0;
					for (const FVector2D& O : Buildings)
					{
						Count += FVector2D::Distance(B, O) < 25000.f ? 1 : 0;
					}
					Groups.Add({ Count, B });
				}
				Groups.Sort([](const TPair<int32, FVector2D>& A, const TPair<int32, FVector2D>& B) { return A.Key > B.Key; });
				TArray<FVector2D> Shown;
				for (const TPair<int32, FVector2D>& Group : Groups)
				{
					bool bNear = false;
					for (const FVector2D& S : Shown) { bNear |= FVector2D::Distance(S, Group.Value) < 60000.f; }
					if (bNear || Shown.Num() >= 3)
					{
						continue;
					}
					Shown.Add(Group.Value);
					const FVector At(Group.Value.X, Group.Value.Y, Description->HeightAt(FVector(Group.Value, 0.f)));
					State->Views.Add({ FString::Printf(TEXT("Ort%d_%dGeb_weit"), Shown.Num(), Group.Key), At, 45000.f, -50.f, 30.f });
					State->Views.Add({ FString::Printf(TEXT("Ort%d_nah"), Shown.Num()), At, 15000.f, -35.f, 200.f });
				}
				State->Phase = 0;
				return false;
			}
			if (MilLandscapeTest::FindSpot(*Description, Water, FGameplayTag(), 0.f, P))
			{
				State->Views.Add({ TEXT("Fluss_nah"), P, 5000.f, -30.f, 40.f });
				State->Views.Add({ TEXT("Fluss_mittel"), P, 15000.f, -40.f, 120.f });
			}
			if (MilLandscapeTest::FindSpot(*Description, Field, FGameplayTag(), 0.f, P))
			{
				State->Views.Add({ TEXT("Feld"), P, 20000.f, -40.f, 30.f });
			}
			if (Meadow.IsValid() && MilLandscapeTest::FindSpot(*Description, Meadow, Forest, 2000.f, P))
			{
				State->Views.Add({ TEXT("Wiese_Waldrand"), P, 8000.f, -30.f, 200.f });
			}
			const FVector2D C = Description->Center;
			State->Views.Add({ TEXT("Uebersicht"), FVector(C.X, C.Y, 0.f), 80000.f, -40.f, 35.f });
			State->Phase = 0;
			return false;
		}
		if (State->View >= State->Views.Num())
		{
			UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
			AddInfo(FString::Printf(TEXT("%d Bilder: %s/Landscape_*.png"), State->Views.Num(), *Folder));
			return true;
		}
		const FView& View = State->Views[State->View];
		switch (State->Phase)
		{
		case 0:
			Camera->FocusOn(View.Focus);
			Camera->SetViewAngles(View.Yaw, View.Pitch);
			Camera->SetZoomDistance(View.Distance);
			State->Since = Now;
			State->Phase = 1;
			return false;
		case 1:
			if (Now - State->Since < (State->View == 0 ? 15.0 : 6.0))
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
		FFileHelper::SaveArrayToFile(Png, *(Folder / FString::Printf(TEXT("%s_%d_%s.png"), bTowns ? TEXT("Towns") : TEXT("Landscape"), State->View, *View.Name)));
		++State->View;
		State->Phase = 0;
		return false;
	}));
	return true;
}

#endif
