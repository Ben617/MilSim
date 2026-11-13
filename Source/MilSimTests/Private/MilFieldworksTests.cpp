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
#include "MilStructure.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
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

// FW-M2: Absenkung im Graben - voll in der Grube, quer am Wandrand auslaufend, laengs ueber das Ende hinaus (Fugen)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFloorDropTest, "MilSim.Core.Fieldworks.FloorDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilFloorDropTest::RunTest(const FString& Parameters)
{
	using MilSim::Structure::FloorDrop;
	const FVector C(1000.f, 2000.f, 0.f);
	const FVector2D Pit(60.f, 150.f);
	TestEqual(TEXT("Mitte: volle Tiefe"), FloorDrop(C, 0.f, Pit, 180.f, C), 180.f, 0.01f);
	TestEqual(TEXT("an der Fuge (Ende der Grube): volle Tiefe"), FloorDrop(C, 0.f, Pit, 180.f, C + FVector(0.f, 150.f, 0.f)), 180.f, 0.01f);
	TestEqual(TEXT("40 cm ueber das Ende: auf dem Gelaende"), FloorDrop(C, 0.f, Pit, 180.f, C + FVector(0.f, 190.f, 0.f)), 0.f, 0.01f);
	TestEqual(TEXT("auf dem Wall: auf dem Gelaende"), FloorDrop(C, 0.f, Pit, 180.f, C + FVector(130.f, 0.f, 0.f)), 0.f, 0.01f);
	const float Edge = FloorDrop(C, 0.f, Pit, 180.f, C + FVector(55.f, 0.f, 0.f));
	TestTrue(TEXT("an der Wand: Einstieg (zwischen 0 und voll)"), Edge > 0.f && Edge < 180.f);
	TestEqual(TEXT("gedreht: Wall quer zur Achse"), FloorDrop(C, 90.f, Pit, 180.f, C + FVector(0.f, 130.f, 0.f)), 0.f, 0.01f);
	TestEqual(TEXT("gedreht: laengs in der Grube"), FloorDrop(C, 90.f, Pit, 180.f, C + FVector(120.f, 0.f, 0.f)), 180.f, 0.01f);
	TestEqual(TEXT("nicht eingegraben"), FloorDrop(C, 0.f, Pit, 0.f, C), 0.f);
	return true;
}

// FW-M2: Ein Soldat, der ruhend auf dem Wall eines tiefen Grabens steht, rueckt in die Grube und steht auf der Sohle
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchWalkTest, "MilSim.Game.Integration.TrenchWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchWalkTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering || !Units)
		{
			return false;
		}
		const UMilStructureDefinition* Deep = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchDeep"), false));
		const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
		if (!TestNotNull(TEXT("tiefer Graben"), Deep) || !TestNotNull(TEXT("Schuetze"), Rifleman))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector2D C = Description->Center + FVector2D(-3000.f, 2500.f);
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		TArray<FMilLineSegment> Plan;
		Engineering->PlanStructureLine(*Deep, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false, Plan);
		Engineering->PlaceFinishedLine(*Deep, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false, Blue);
		const FMilLineSegment* Segment = Plan.FindByPredicate([](const FMilLineSegment& S) { return !S.bCorner; });
		if (!TestNotNull(TEXT("Abschnitt geplant"), Segment))
		{
			return true;
		}
		const FVector Front = FRotator(0.f, Segment->Yaw, 0.f).Vector();
		FMilUnitSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = Segment->Location + Front * 120.f;	// auf der Brustwehr
		Params.Yaw = Segment->Yaw;
		const FMilUnitId Unit = Units->CreateUnit(*Rifleman, Params);
		FMilUnitStore& Store = Units->GetStoreMutable();
		const int32 i = Store.IndexOf(Unit);
		if (!TestTrue(TEXT("Soldat erzeugt"), i != INDEX_NONE))
		{
			return true;
		}
		TestEqual(TEXT("auf dem Wall: nicht abgesenkt"), Engineering->GetFloorDropAt(Store.GetTransforms()[i].Location), 0.f, 1.f);
		Engineering->UpdateOccupancy();
		const FVector Now = Store.GetTransforms()[i].Location;
		const FVector Local = FRotator(0.f, -Segment->Yaw, 0.f).RotateVector((Now - Segment->Location) * FVector(1.f, 1.f, 0.f));
		TestTrue(TEXT("in die Grube gerueckt"), FMath::Abs(Local.X) <= Deep->GetDigHalfExtent().X);
		TestEqual(TEXT("auf der Sohle (1,8 m)"), Engineering->GetFloorDropOfUnit(i, Now), Deep->DigDepth, 1.f);
		// laengs durch den ganzen Graben: ueberall abgesenkt, auch an den Fugen und Ecken
		int32 Low = 0, Samples = 0;
		for (int32 k = 0; k + 1 < Plan.Num(); ++k)
		{
			for (int32 t = 0; t < 4; ++t, ++Samples)
			{
				const FVector P = FMath::Lerp(Plan[k].Location, Plan[k + 1].Location, t / 4.f);
				const float Drop = Engineering->GetFloorDropAt(P);
				Low += Drop > Deep->DigDepth * 0.9f ? 1 : 0;
				if (Drop <= Deep->DigDepth * 0.9f)
				{
					AddInfo(FString::Printf(TEXT("flach bei Stueck %d (%s) -> %d (%s), t=%d: %.0f cm"), k, Plan[k].bCorner ? TEXT("Ecke") : TEXT("Abschnitt"),
						k + 1, Plan[k + 1].bCorner ? TEXT("Ecke") : TEXT("Abschnitt"), t, Drop));
				}
			}
		}
		TestEqual(TEXT("entlang der Achse durchgehend auf der Sohle"), Low, Samples);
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
		FVector Focus[5];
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
		// FW-M3: Bunker Holz/Beton und Kampfstaende (Reihe laengs Y, Scharten nach +X)
		{ TEXT("Stellungen_A"), 2, 180.f, -35.f, 4200.f },
		{ TEXT("Stellungen_B"), 2, 0.f, -35.f, 4200.f },
		{ TEXT("Kampfstaende_Nah_A"), 3, 160.f, -28.f, 1800.f },
		{ TEXT("Kampfstaende_Nah_B"), 3, -20.f, -28.f, 1800.f },
		{ TEXT("Bunker_Nah"), 4, 200.f, -25.f, 2000.f },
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
					const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
					Engineering->PlaceFinishedLine(*Def, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false, Blue);
					// FW-M2: Soldaten auf den Waellen - sie ruecken in die Grube und stehen auf der Sohle
					TArray<FMilLineSegment> Plan;
					Engineering->PlanStructureLine(*Def, ZigZag(Focus), Focus - FVector(0.f, 3000.f, 0.f), false, Plan);
					UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
					const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
					for (int32 k = 1; Units && Rifleman && k < Plan.Num(); k += 2)
					{
						FMilUnitSpawnParams Params;
						Params.Faction = Blue;
						Params.Location = Plan[k].Location + FRotator(0.f, Plan[k].Yaw, 0.f).Vector() * 120.f;
						Params.Location.Z = Focus.Z;
						FHitResult Ground;
						if (World->LineTraceSingleByChannel(Ground, Params.Location + FVector(0.f, 0.f, 5000.f), Params.Location - FVector(0.f, 0.f, 5000.f), ECC_WorldStatic))
						{
							Params.Location.Z = Ground.ImpactPoint.Z;
						}
						Params.Yaw = Plan[k].Yaw;
						Units->CreateUnit(*Rifleman, Params);
					}
				}
			}
			// FW-M3: Bunker und Kampfstaende in einer Reihe, je ein Soldat darin
			{
				const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
				const TCHAR* Kinds[] = { TEXT("Bunker"), TEXT("BunkerConcrete"), TEXT("FightPosRifleWood"), TEXT("FightPosRifleConcrete"),
					TEXT("FightPosMGWood"), TEXT("FightPosMGConcrete"), TEXT("FightPosATWood"), TEXT("FightPosATConcrete") };
				// trockener Platz fuer eine Reihe von 40 m (laengs Y), nicht im Fluss
				FVector2D C = Description->Center + FVector2D(8000.f, 0.f);
				const FVector2D Candidates[] = { { 8000.f, 0.f }, { -8000.f, 0.f }, { 8000.f, -8000.f }, { -8000.f, 8000.f }, { 0.f, 12000.f },
					{ 0.f, -12000.f }, { 12000.f, 6000.f }, { -12000.f, -6000.f } };
				for (const FVector2D& Offset : Candidates)
				{
					bool bDry = true;
					for (float Dx = -2000.f; Dx <= 2000.f && bDry; Dx += 1000.f)
					{
						for (float Dy = -1000.f; Dy <= 5000.f && bDry; Dy += 500.f)
						{
							const FVector2D P = Description->Center + Offset + FVector2D(Dx, Dy);
							bDry = Description->WaterDepthAt(FVector(P, 0.f)) <= 0.f;
						}
					}
					if (bDry)
					{
						C = Description->Center + Offset;
						break;
					}
				}
				auto Ground = [&](float X, float Y)
				{
					FVector P(X, Y, Description->HeightAt(FVector(X, Y, 0.f)));
					FHitResult Hit;
					if (World->LineTraceSingleByChannel(Hit, FVector(X, Y, 500000.f), FVector(X, Y, -500000.f), ECC_WorldStatic))
					{
						P.Z = Hit.ImpactPoint.Z;
					}
					return P;
				};
				UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
				const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
				float Y = C.Y;
				for (int32 k = 0; k < UE_ARRAY_COUNT(Kinds); ++k)
				{
					const UMilStructureDefinition* Def = Engineering->FindDefinition(
						FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Kinds[k]), false));
					if (!Def)
					{
						AddError(FString::Printf(TEXT("Bauwerk fehlt: %s"), Kinds[k]));
						continue;
					}
					Y += Def->HalfExtent.Y;
					const FVector At = Ground(C.X, Y);
					Engineering->PlaceFinishedStructure(*Def, At, 0.f, Blue);
					if (Units && Rifleman && Def->Slots.Num() > 0)
					{
						FMilUnitSpawnParams Params;
						Params.Faction = Blue;
						Params.Location = At + FVector(Def->Slots[0].Offset, 0.f);
						Units->CreateUnit(*Rifleman, Params);
					}
					if (k == 0) { State->Focus[4] = At + FVector(0.f, 400.f, 0.f); }
					if (k == 3) { State->Focus[2] = At; }
					if (k == 5) { State->Focus[3] = At; }
					Y += Def->HalfExtent.Y + 350.f;
				}
			}
			Engineering->UpdateOccupancy();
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
