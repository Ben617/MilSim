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
#include "MilSaveGame.h"
#include "MilSurfaceSubsystem.h"
#include "NavigationSystem.h"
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
			if (Plan[k].bEnd || Plan[k + 1].bEnd)
			{
				continue;	// Stirnwaende (FW-M4) stehen am Ende der Liste, nicht in Linienfolge
			}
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
		FVector Focus[13];
		TArray<FMilUnitId> TunnelSquad;	// FW-M6: Besatzung des Bunkers, die beim Tunnelbild durch den Tunnel geht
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
		// FW-M4: eingebaut in den tiefen Graben (Focus 1): hinein, davor, dahinter
		{ TEXT("Einbau_Ueberblick"), 1, 210.f, -45.f, 3200.f },
		{ TEXT("Einbau_Davor"), 5, 230.f, -35.f, 1300.f },
		{ TEXT("Einbau_Hinein"), 6, 200.f, -45.f, 1100.f },
		{ TEXT("Einbau_Hinein_Oben"), 6, 200.f, -88.f, 1000.f },
		{ TEXT("Einbau_Dahinter"), 7, 20.f, -35.f, 1700.f },
		// FW-M5: eingegraben und besetzt - geschlossen (weiter weg) und in der Schnittansicht (nah, Decke ab)
		{ TEXT("Eingegraben_Bunker"), 8, 210.f, -30.f, 3000.f },
		{ TEXT("Eingegraben_Bunker_Schnitt"), 8, 200.f, -55.f, 1500.f },
		{ TEXT("Eingegraben_Unterstand_Schnitt"), 9, 160.f, -60.f, 1300.f },
		// FW-M6: Tunnel vom Bunker zum Unterstand - Spur von aussen, Schnitt mit Durchgehenden
		{ TEXT("Tunnel_Spur"), 10, 150.f, -40.f, 3200.f },
		// GK-M1/GK-M4: frei gezeichneter flacher Graben, offener MG-Kampfstand hinein, offener Schuetzen-Kampfstand dahinter,
		// ein Trupp besetzt den Graben
		{ TEXT("Offen_Graben_besetzt"), 11, 200.f, -40.f, 2400.f },
		{ TEXT("Offen_Kampfstand_Nah"), 12, 215.f, -38.f, 1000.f },
		{ TEXT("Offen_Kampfstand_Oben"), 12, 200.f, -85.f, 900.f },
		{ TEXT("Tunnel_Schnitt"), 10, 120.f, -60.f, 1300.f },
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
					// FW-M4: in den tiefen Graben einbauen - Kampfstand hinein, MG-Kampfstand davor, Bunker dahinter
					if (l == 1)
					{
						TArray<const FMilLineSegment*> Pieces;
						for (const FMilLineSegment& Segment : Plan)
						{
							if (!Segment.bCorner && !Segment.bEnd)
							{
								Pieces.Add(&Segment);
							}
						}
						auto Attach = [&](const TCHAR* Tag, int32 Piece, float Offset, int32 FocusIndex)
						{
							const UMilStructureDefinition* S = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
							if (S && Pieces.IsValidIndex(Piece))
							{
								FMilTrenchSnap Snap;
								Engineering->PlaceFinishedAttached(*S, Pieces[Piece]->Location + FRotator(0.f, Pieces[Piece]->Yaw, 0.f).Vector() * Offset, false, Blue, &Snap);
								State->Focus[FocusIndex] = FVector(Snap.Location.X, Snap.Location.Y, Focus.Z);
							}
						};
						Attach(TEXT("FightPosMGConcrete"), 5, 350.f, 5);
						Attach(TEXT("FightPosRifleWood"), 2, 0.f, 6);
						Attach(TEXT("Bunker"), 9, -500.f, 7);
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
			// FW-M5: Bunker und Unterstand frei gebaut (mit Eingangsgraben) hinter der Reihe, besetzt
			{
				const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
				UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
				const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
				const FVector Row = State->Focus[4];
				const TCHAR* DugTags[2] = { TEXT("MilSim.Structure.Bunker"), TEXT("MilSim.Structure.Dugout") };
				for (int32 k = 0; k < 2; ++k)
				{
					const UMilStructureDefinition* Def = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(DugTags[k], false));
					if (!Def || !Units || !Rifleman)
					{
						AddError(TEXT("Bunker/Unterstand oder Schuetze fehlt"));
						continue;
					}
					FVector At = Row + FVector(-1800.f, k * 1200.f, 0.f);
					FHitResult Hit;
					if (World->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 5000.f), At - FVector(0.f, 0.f, 5000.f), ECC_WorldStatic))
					{
						At.Z = Hit.ImpactPoint.Z;
					}
					Engineering->PlaceFinishedStructure(*Def, At, 0.f, Blue);
					State->Focus[8 + k] = At;
					TArray<FMilUnitId> Squad;
					for (int32 n = 0; n < (k == 0 ? 6 : 4); ++n)
					{
						FMilUnitSpawnParams Params;
						Params.Faction = Blue;
						Params.Location = At + FVector(Def->GetEntrance().X - 300.f, -150.f + n * 80.f, 0.f);
						Squad.Add(Units->CreateUnit(*Rifleman, Params));
					}
					Engineering->StartOccupy(Squad, At, Blue);
					if (k == 0)
					{
						State->TunnelSquad = Squad;
					}
				}
				// FW-M6: Tunnel vom Bunker zum Unterstand
				if (const UMilStructureDefinition* Tunnel = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Tunnel"), false)))
				{
					const TArray<FVector> Line = { State->Focus[8], State->Focus[9] };
					Engineering->PlaceFinishedLine(*Tunnel, Line, State->Focus[8] - FVector(2000.f, 0.f, 0.f), false, Blue);
					State->Focus[10] = (State->Focus[8] + State->Focus[9]) * 0.5f;
				}
				else
				{
					AddError(TEXT("Tunnel fehlt"));
				}
			}
			// GK-M1/GK-M4: frei gezeichneter Graben mit offenen Kampfstaenden, besetzt
			{
				const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
				UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
				const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
				auto Def = [Engineering](const TCHAR* Tag) { return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false)); };
				const UMilStructureDefinition* Shallow = Def(TEXT("TrenchShallow"));
				const UMilStructureDefinition* OpenMG = Def(TEXT("FightPosMGOpen"));
				const UMilStructureDefinition* OpenRifle = Def(TEXT("FightPosRifleOpen"));
				if (Shallow && OpenMG && OpenRifle && Units && Rifleman)
				{
					const FVector Base = State->Focus[4] + FVector(-4500.f, 0.f, 0.f);
					TArray<FVector> Points;
					for (int32 k = 0; k <= 16; ++k)
					{
						FVector P = Base + FVector(FMath::Sin(k * 0.35f) * 150.f + (k % 2 ? 20.f : -20.f), -1000.f + k * 130.f, 0.f);
						P.Z = Description->HeightAt(P);
						Points.Add(P);
					}
					Engineering->PlaceFinishedLine(*Shallow, Points, Base - FVector(3000.f, 0.f, 0.f), false, Blue);	// Front nach +X
					FMilTrenchSnap Snap;
					Engineering->PlaceFinishedAttached(*OpenMG, Points[10], false, Blue, &Snap);
					State->Focus[12] = Snap.Location;
					Engineering->PlaceFinishedAttached(*OpenRifle, Points[14] - FVector(350.f, 0.f, 0.f), false, Blue);
					TArray<FMilUnitId> Squad;
					for (int32 n = 0; n < 8; ++n)
					{
						FMilUnitSpawnParams Params;
						Params.Faction = Blue;
						Params.Location = Points[3 + n] - FVector(500.f, 0.f, 0.f);
						Squad.Add(Units->CreateUnit(*Rifleman, Params));
					}
					Engineering->StartOccupy(Squad, Points[8], Blue);
					State->Focus[11] = Points[8];
				}
				else
				{
					AddError(TEXT("flacher Graben, offene Kampfstaende oder Schuetze fehlen"));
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
			if (View.Name == TEXT("Tunnel_Schnitt"))
			{
				// FW-M6: die Bunkerbesatzung geht durch den Tunnel in den Unterstand
				const int32 Sent = Engineering->StartTunnelTransit(State->TunnelSquad, State->Focus[9], FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")), true);
				AddInfo(FString::Printf(TEXT("Tunnel: %d Soldaten gehen hindurch"), Sent));
			}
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

// FW-M4: Einbau in Graeben - hinein (Abschnitt ueberbaut, Sohle des Bauwerks), davor (Verbindungsgraben, Abzweig nach vorn),
// dahinter (Eingang zum Graben, Abzweig nach hinten), darueber (Graben bleibt); Stirnwaende an beiden Linienenden
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchAttachTest, "MilSim.Game.Integration.TrenchAttach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchAttachTest::RunTest(const FString& Parameters)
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
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering)
		{
			return false;
		}
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Deep = Def(TEXT("TrenchDeep"));
		const UMilStructureDefinition* Rifle = Def(TEXT("FightPosRifleWood"));
		const UMilStructureDefinition* MG = Def(TEXT("FightPosMGConcrete"));
		const UMilStructureDefinition* Bunker = Def(TEXT("Bunker"));
		if (!TestTrue(TEXT("Definitionen"), Deep && Rifle && MG && Bunker) || !TestNotNull(TEXT("Stirnwand"), Deep->LineEnd.Get())
			|| !TestNotNull(TEXT("Verbindungsstueck"), Deep->LineConnector.Get()))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector2D C = Description->Center + FVector2D(-3000.f, -2500.f);
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		const FVector From = Focus - FVector(0.f, 3000.f, 0.f);
		TArray<FMilLineSegment> Plan;
		Engineering->PlanStructureLine(*Deep, ZigZag(Focus), From, false, Plan);
		const int32 First = Engineering->GetStructures().Num();
		Engineering->PlaceFinishedLine(*Deep, ZigZag(Focus), From, false, Blue);
		TArray<int32> Pieces;	// Plan-Index der Grabenabschnitte (ohne Ecken und Enden)
		int32 Ends = 0;
		for (int32 k = 0; k < Plan.Num(); ++k)
		{
			Ends += Plan[k].bEnd ? 1 : 0;
			if (!Plan[k].bCorner && !Plan[k].bEnd)
			{
				Pieces.Add(k);
			}
		}
		TestEqual(TEXT("Stirnwand an beiden Enden"), Ends, 2);
		if (!TestTrue(FString::Printf(TEXT("genug Abschnitte (%d)"), Pieces.Num()), Pieces.Num() >= 11))
		{
			return true;
		}
		FMilTrenchSnap Probe;
		TestFalse(TEXT("Graben selbst rastet nicht ein"), Engineering->SnapToTrench(*Deep, Plan[Pieces[1]].Location, false, Probe));
		TestFalse(TEXT("fern vom Graben kein Einrasten"), Engineering->SnapToTrench(*Rifle, Focus + FVector(0.f, -6000.f, 0.f), false, Probe));

		// hinein: Kampfstand auf der Achse eines Abschnitts
		const FMilLineSegment& A = Plan[Pieces[1]];
		FMilTrenchSnap Snap;
		const int32 Into = Engineering->PlaceFinishedAttached(*Rifle, A.Location + FVector(20.f, 10.f, 0.f), false, Blue, &Snap);
		TestTrue(TEXT("hinein: gesetzt"), Engineering->GetStructures().IsValidIndex(Into));
		TestTrue(TEXT("hinein: Art"), Snap.Mode == EMilTrenchAttach::Into);
		// GK-M4: hinein rastet auf der Grabenachse am Mauszeiger ein (nicht mehr auf der Mitte des 3-m-Abschnitts)
		TestTrue(TEXT("hinein: auf der Grabenachse am Mauszeiger"), FVector::Dist2D(Snap.Location, A.Location) < 25.0);
		TestTrue(TEXT("hinein: Abschnitt ueberbaut"), Snap.Covered.Contains(Snap.Trench) && Engineering->GetStructures()[Snap.Trench].TrenchVariant == 1);
		TestEqual(TEXT("hinein: Sohle des Kampfstands (0,8 m)"), Engineering->GetFloorDropAt(A.Location), Rifle->DigDepth, 1.f);

		// davor: MG-Kampfstand vor der Brustwehr, Verbindungsgraben zum Eingang
		const FMilLineSegment& B = Plan[Pieces[5]];
		const FVector FrontB = FRotator(0.f, B.Yaw, 0.f).Vector();
		const int32 Front = Engineering->PlaceFinishedAttached(*MG, B.Location + FrontB * 350.f, false, Blue, &Snap);
		TestTrue(TEXT("davor: gesetzt"), Engineering->GetStructures().IsValidIndex(Front));
		TestTrue(TEXT("davor: Art"), Snap.Mode == EMilTrenchAttach::Front);
		TestEqual(TEXT("davor: neben dem Graben"), static_cast<float>(FVector::DotProduct(Snap.Location - B.Location, FrontB)),
			static_cast<float>(Deep->HalfExtent.X + MG->HalfExtent.X), 2.f);
		TestTrue(TEXT("davor: Front wie der Graben"), FMath::Abs(FMath::FindDeltaAngleDegrees(Snap.Yaw, B.Yaw)) < 1.f);
		TestTrue(TEXT("davor: Verbindungsgraben"), Snap.Connectors.Num() >= 1);
		TestEqual(TEXT("davor: Abzweig nach vorn"), static_cast<int32>(Engineering->GetStructures()[Snap.Trench].TrenchVariant), 2);
		int32 DeepConnector = 0;
		for (const FMilLineSegment& Connector : Snap.Connectors)
		{
			DeepConnector += Engineering->GetFloorDropAt(Connector.Location) > Deep->DigDepth * 0.9f ? 1 : 0;
		}
		TestEqual(TEXT("davor: Verbindungsgraben auf Grabentiefe"), DeepConnector, Snap.Connectors.Num());
		TestEqual(TEXT("davor: im Kampfstand dessen Sohle"), Engineering->GetFloorDropAt(Snap.Location), MG->DigDepth, 1.f);

		// dahinter: Bunker hinter dem Graben, Eingang zum Graben
		const FMilLineSegment& D = Plan[Pieces[9]];
		const FVector FrontD = FRotator(0.f, D.Yaw, 0.f).Vector();
		const int32 Rear = Engineering->PlaceFinishedAttached(*Bunker, D.Location - FrontD * 500.f, false, Blue, &Snap);
		TestTrue(TEXT("dahinter: gesetzt"), Engineering->GetStructures().IsValidIndex(Rear));
		TestTrue(TEXT("dahinter: Art"), Snap.Mode == EMilTrenchAttach::Rear);
		// Spieltest 2026-11-14: Bunker dahinter wie bisher mit dem Eingang zum Graben (nur Kampfstaende schauen dahinter zur Front)
		TestTrue(TEXT("dahinter: Eingang zum Graben"), FMath::Abs(FMath::FindDeltaAngleDegrees(Snap.Yaw, D.Yaw + 180.f)) < 1.f);
		TestTrue(TEXT("dahinter: Verbindungsgraben"), Snap.Connectors.Num() >= 1);
		TestEqual(TEXT("dahinter: Abzweig nach hinten"), static_cast<int32>(Engineering->GetStructures()[Snap.Trench].TrenchVariant), 3);

		// darueber (Alt): Graben bleibt unveraendert
		const FMilLineSegment& E = Plan[Pieces[Pieces.Num() - 1]];
		Engineering->PlaceFinishedAttached(*Rifle, E.Location, true, Blue, &Snap);
		TestTrue(TEXT("darueber: Art"), Snap.Mode == EMilTrenchAttach::Over);
		TestEqual(TEXT("darueber: Graben bleibt"), static_cast<int32>(Engineering->GetStructures()[Snap.Trench].TrenchVariant), 0);
		TestTrue(TEXT("darueber: kein Verbindungsgraben"), Snap.Connectors.IsEmpty() && Snap.Covered.IsEmpty());

		// Ein ueberbauter bzw. abgezweigter Abschnitt rastet nicht noch einmal ein
		TestTrue(TEXT("belegter Abschnitt wird uebergangen"), !Engineering->SnapToTrench(*Rifle, A.Location, false, Probe) || Probe.Trench != Into);
		AddInfo(FString::Printf(TEXT("%d Grabenstuecke, Bauwerke ab Index %d"), Plan.Num(), First));
		return true;
	}));
	return true;
}

// Abzweig (Benutzer 2026-12-01: "bei den Graeben will ich Abzweigungen machen koennen"): Eine Grabenlinie, die an
// einem vorhandenen Graben beginnt bzw. endet, rastet an dessen Wand ein, hat dort keine Stirnwand, und der vorhandene
// Graben bekommt eine Oeffnung auf dieser Seite. Verbindungsgraben zwischen zwei Graeben: beide Enden Abzweig.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchBranchTest, "MilSim.Game.Integration.TrenchBranch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchBranchTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	// Das Navmesh der Talkarte entsteht nach dem Laden - bis zu 90 s auf einen begehbaren Platz warten
	TSharedRef<double> Started = MakeShared<double>(0.0);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Started]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering)
		{
			return false;
		}
		const UMilStructureDefinition* Deep = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchDeep"), false));
		if (!TestNotNull(TEXT("Tiefer Graben"), Deep) || !TestNotNull(TEXT("Stirnwand"), Deep->LineEnd.Get()))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		// Navmesh gibt es auf der Talkarte nur um Einheiten (Rufer): ein Schuetze in der Mitte des Platzes
		UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
		const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
		if (*Started <= 0.0 && Units && Rifleman)
		{
			FMilUnitSpawnParams Params;
			Params.Faction = Blue;
			const FVector2D Mid = Description->Center + FVector2D(-2000.f, -2500.f);
			Params.Location = FVector(Mid.X, Mid.Y, Description->HeightAt(FVector(Mid, 0.f)));
			Units->CreateUnit(*Rifleman, Params);
		}
		// trockener, begehbarer Platz fuer zwei Graeben im Abstand von 20 m samt Abzweig - nahe am Ort von TrenchAttach
		// (Navmesh gibt es nur um die Rufer)
		FVector2D C = FVector2D::ZeroVector;
		bool bSite = false;
		for (int32 Ring = 0; Ring <= 3 && !bSite; ++Ring)
		{
			for (int32 X = -Ring; X <= Ring && !bSite; ++X)
			{
				for (int32 Y = -Ring; Y <= Ring && !bSite; ++Y)
				{
					if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) != Ring)
					{
						continue;
					}
					const FVector2D Probe = Description->Center + FVector2D(-3000.f + X * 1000.f, -2500.f + Y * 1000.f);
					auto At = [Description, &Probe](float DX, float DY) { return FVector(Probe.X + DX, Probe.Y + DY, Description->HeightAt(FVector(Probe.X + DX, Probe.Y + DY, 0.f))); };
					// alle Stuecke der beiden Graeben und einer Querlinie dazwischen muessen sich bauen lassen
					bool bAll = true;
					for (const TArray<FVector>& Test : { TArray<FVector>{ At(0.f, -1000.f), At(0.f, 1000.f) }, TArray<FVector>{ At(2000.f, -1000.f), At(2000.f, 1000.f) },
						TArray<FVector>{ At(0.f, 0.f), At(2000.f, 0.f) } })
					{
						TArray<FMilLineSegment> Probing;
						Engineering->PlanStructureLine(*Deep, Test, At(-3000.f, 0.f), false, Probing);
						for (const FMilLineSegment& Segment : Probing)
						{
							bAll = bAll && Segment.bValid;
						}
					}
					if (bAll)
					{
						C = Probe;
						bSite = true;
					}
				}
			}
		}
		if (*Started <= 0.0)
		{
			*Started = FPlatformTime::Seconds();
		}
		if (!bSite && FPlatformTime::Seconds() - *Started < 90.0)
		{
			return false;	// weiter warten
		}
		AddInfo(FString::Printf(TEXT("Platz nach %.1f s"), FPlatformTime::Seconds() - *Started));
		if (!TestTrue(TEXT("trockener Platz gefunden"), bSite))
		{
			return true;
		}
		auto Ground = [Description](float X, float Y) { return FVector(X, Y, Description->HeightAt(FVector(X, Y, 0.f))); };
		const FVector From = Ground(C.X - 3000.f, C.Y);
		// zwei parallele Graeben laengs Y, 20 m Abstand
		const TArray<FVector> MainA = { Ground(C.X, C.Y - 1000.f), Ground(C.X, C.Y + 1000.f) };
		const TArray<FVector> MainB = { Ground(C.X + 2000.f, C.Y - 1000.f), Ground(C.X + 2000.f, C.Y + 1000.f) };
		// Gesamtlauf: die Karte kann Graeben frueherer Tests enthalten - Nummern relativ dazu
		const int32 Base = Engineering->GetTrenchLines().Num();
		Engineering->PlaceFinishedLine(*Deep, MainA, From, false, Blue);
		Engineering->PlaceFinishedLine(*Deep, MainB, From, false, Blue);
		if (!TestEqual(TEXT("zwei Graeben"), Engineering->GetTrenchLines().Num(), Base + 2))
		{
			return true;
		}
		const float PitHalf = Engineering->GetTrenchLines()[Base].Profile.PitHalf;

		// kein Abzweig: am Graben entlang gezeichnet, und am Grabenende (dort ist die Stirnwand)
		FVector Along = Ground(C.X + 50.f, C.Y);
		TestEqual(TEXT("entlang: kein Abzweig"), Engineering->SnapTrenchBranch(Along, Ground(C.X + 50.f, C.Y + 800.f)), static_cast<int32>(INDEX_NONE));
		FVector AtEnd = MainA[1];
		TestEqual(TEXT("am Grabenende: kein Abzweig"), Engineering->SnapTrenchBranch(AtEnd, Ground(C.X - 2000.f, C.Y + 1000.f)), static_cast<int32>(INDEX_NONE));

		// 1) Abzweig nach Osten aus der Mitte von A, 10 m lang (Anfang 1 m neben der Achse gezeichnet)
		const TArray<FVector> West = { Ground(C.X + 100.f, C.Y), Ground(C.X + 1000.f, C.Y) };
		TArray<FMilLineSegment> Plan;
		Engineering->PlanStructureLine(*Deep, West, From, false, Plan);
		int32 Ends = 0, Invalid = 0;
		for (const FMilLineSegment& Segment : Plan)
		{
			Ends += Segment.bEnd ? 1 : 0;
			Invalid += Segment.bValid ? 0 : 1;
			if (!Segment.bValid)
			{
				AddInfo(FString::Printf(TEXT("ungueltig bei %s: %s"), *Segment.Location.ToString(), *Segment.Reason));
			}
		}
		TestEqual(TEXT("Abzweig: nur eine Stirnwand (am freien Ende)"), Ends, 1);
		TestEqual(TEXT("Abzweig: alle Stuecke gueltig (Ueberlappung mit dem Graben zaehlt nicht)"), Invalid, 0);
		Engineering->PlaceFinishedLine(*Deep, West, From, false, Blue);
		if (!TestEqual(TEXT("Abzweig: neue Linie"), Engineering->GetTrenchLines().Num(), Base + 3))
		{
			return true;
		}
		const FMilTrenchLineState& Branch = Engineering->GetTrenchLines()[Base + 2];
		TestEqual(TEXT("Abzweig: Anfang an der Wand von A"), static_cast<float>(FMath::Abs(Branch.RawPoints[0].X - C.X)), PitHalf, 2.f);
		TestTrue(TEXT("Abzweig: Anfang auf der Ostseite"), Branch.RawPoints[0].X > C.X);
		TestTrue(TEXT("Abzweig: Linie ohne Stirnwand am Anfang"), FVector::Dist2D(Branch.Line->Points[0], Branch.RawPoints[0]) < 1.0);
		const MilSim::TrenchMesh::FLine& LineA = *Engineering->GetTrenchLines()[Base].Line;
		if (TestEqual(TEXT("A: eine Oeffnung"), LineA.Branches.Num(), 1))
		{
			const MilSim::TrenchMesh::FOpening& O = LineA.Branches[0];
			TestEqual(TEXT("A: Oeffnung an der Abzweigstelle"), O.S, LineA.Project(Ground(C.X, C.Y)), 5.f);
			FVector2D Pos, Tangent, Front;
			float Scale = 1.f;
			LineA.Frame(O.S, Pos, Tangent, Front, Scale);
			TestTrue(TEXT("A: Oeffnung auf der Seite des Abzweigs"), Front.X * O.Side > 0.f);
		}
		// Grube durchgehend: im Abzweig gleich hinter der Wand von A auf Grabentiefe
		TestTrue(FString::Printf(TEXT("Abzweig: Sohle hinter der Wand (%.0f cm)"), Engineering->GetFloorDropAt(Ground(C.X + PitHalf + 60.f, C.Y))),
			Engineering->GetFloorDropAt(Ground(C.X + PitHalf + 60.f, C.Y)) > Deep->DigDepth * 0.9f);

		// 2) Verbindungsgraben von A nach B: beide Enden Abzweig, keine Stirnwand
		const TArray<FVector> Link = { Ground(C.X + 80.f, C.Y + 600.f), Ground(C.X + 1900.f, C.Y + 600.f) };
		Engineering->PlanStructureLine(*Deep, Link, From, false, Plan);
		Ends = 0;
		for (const FMilLineSegment& Segment : Plan)
		{
			Ends += Segment.bEnd ? 1 : 0;
		}
		TestEqual(TEXT("Verbindung: keine Stirnwand"), Ends, 0);
		Engineering->PlaceFinishedLine(*Deep, Link, From, false, Blue);
		TestEqual(TEXT("Verbindung: A hat zwei Oeffnungen"), Engineering->GetTrenchLines()[Base].Line->Branches.Num(), 2);
		TestEqual(TEXT("Verbindung: B hat eine Oeffnung"), Engineering->GetTrenchLines()[Base + 1].Line->Branches.Num(), 1);
		const FMilTrenchLineState& LinkState = Engineering->GetTrenchLines().Last();
		TestEqual(TEXT("Verbindung: Ende an der Wand von B"), static_cast<float>(FMath::Abs(LinkState.RawPoints.Last().X - (C.X + 2000.f))), PitHalf, 2.f);

		// 3) Speichern und Laden: die Abzweige werden aus der gespeicherten Zeichnung neu bestimmt
		auto Openings = [Engineering, Base]()
		{
			TArray<TArray<float>> Result;
			for (int32 l = Base; l < Base + 4; ++l)
			{
				TArray<float> S;
				for (const MilSim::TrenchMesh::FOpening& O : Engineering->GetTrenchLines()[l].Line->Branches)
				{
					S.Add(O.S * O.Side);
				}
				S.Sort();
				Result.Add(S);
			}
			return Result;
		};
		const TArray<TArray<float>> Before = Openings();
		TArray<FVector> FirstPoints;
		for (int32 l = Base; l < Base + 4; ++l)
		{
			FirstPoints.Add(Engineering->GetTrenchLines()[l].Line->Points[0]);
		}
		TArray<FMilSavedStructure> Saved;
		TArray<FMilSavedMinefield> Fields;
		TArray<FMilSavedIED> IEDs;
		Engineering->CaptureState(Saved, Fields, IEDs);
		Engineering->RestoreState(Saved, Fields, IEDs);
		if (!TestEqual(TEXT("geladen: alle Grabenlinien"), Engineering->GetTrenchLines().Num(), Base + 4))
		{
			return true;
		}
		const TArray<TArray<float>> After = Openings();
		const TCHAR* Names[] = { TEXT("A"), TEXT("B"), TEXT("Abzweig"), TEXT("Verbindung") };
		for (int32 k = 0; k < 4; ++k)
		{
			TestTrue(FString::Printf(TEXT("geladen: %s an derselben Stelle"), Names[k]),
				FVector::Dist2D(Engineering->GetTrenchLines()[Base + k].Line->Points[0], FirstPoints[k]) < 1.0);
			if (TestEqual(FString::Printf(TEXT("geladen: %s gleich viele Oeffnungen"), Names[k]), After[k].Num(), Before[k].Num()))
			{
				for (int32 i = 0; i < After[k].Num(); ++i)
				{
					TestEqual(FString::Printf(TEXT("geladen: %s Oeffnung %d an Stelle und Seite"), Names[k], i), After[k][i], Before[k][i], 2.f);
				}
			}
		}
		TestEqual(TEXT("geladen: A hat zwei Oeffnungen"), After[0].Num(), 2);
		TestEqual(TEXT("geladen: B hat eine Oeffnung"), After[1].Num(), 1);
		TestTrue(TEXT("geladen: Abzweig ohne Verlaengerung am Anfang"),
			FVector::Dist2D(Engineering->GetTrenchLines()[Base + 2].Line->Points[0], Engineering->GetTrenchLines()[Base + 2].RawPoints[0]) < 1.0);
		TestTrue(FString::Printf(TEXT("geladen: Sohle hinter der Wand (%.0f cm)"), Engineering->GetFloorDropAt(Ground(C.X + PitHalf + 60.f, C.Y))),
			Engineering->GetFloorDropAt(Ground(C.X + PitHalf + 60.f, C.Y)) > Deep->DigDepth * 0.9f);
		return true;
	}));
	return true;
}

// K8-3 (Sichttest 2026-12-02): In grossen und erzeugten Welten entsteht das Navmesh nur um die Rufer. Ein trockener,
// ebener Bauplatz, um den noch keins gebaut ist, gilt trotzdem als Bauplatz; zu steil und Wasser bleiben ungueltig.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlaceWithoutNavmeshTest, "MilSim.Game.Integration.PlaceWithoutNavmesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPlaceWithoutNavmeshTest::RunTest(const FString& Parameters)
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
		UMilSurfaceSubsystem* Surfaces = World ? World->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering || !Surfaces || !Navigation)
		{
			return false;
		}
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		const FVector2D Half = Description->HeightField.SizeCm() * 0.5 - FVector2D(5000.0, 5000.0);
		auto Ground = [Description](const FVector2D& P) { return FVector(P.X, P.Y, Description->HeightAt(FVector(P, 0.f))); };
		auto NoNavNear = [Navigation, &Ground](const FVector2D& P)
		{
			FNavLocation Out;
			return !Navigation->ProjectPointToNavigation(Ground(P), Out, FVector(4000.f, 4000.f, 2000.f));
		};
		// Steigung ueber 10 m: Hoehenunterschied je Strecke, groesster Wert in vier Richtungen
		auto Slope = [Description, &Ground](const FVector2D& P)
		{
			float Max = 0.f;
			for (const FVector2D D : { FVector2D(1000.f, 0.f), FVector2D(-1000.f, 0.f), FVector2D(0.f, 1000.f), FVector2D(0.f, -1000.f) })
			{
				Max = FMath::Max(Max, static_cast<float>(FMath::Abs(Ground(P + D).Z - Ground(P).Z) / 1000.f));
			}
			return Max;
		};
		bool bFlat = false, bSteep = false, bWet = false;
		FVector2D Flat, Steep, Wet;
		for (float X = -Half.X; X <= Half.X; X += 5000.f)
		{
			for (float Y = -Half.Y; Y <= Half.Y; Y += 5000.f)
			{
				const FVector2D P = Description->Center + FVector2D(X, Y);
				if (!NoNavNear(P))
				{
					continue;
				}
				const bool bWater = Surfaces->GetSurfaceAt(Ground(P)) == Water;
				const float S = Slope(P);
				if (!bFlat && !bWater && S < 0.15f)
				{
					Flat = P;
					bFlat = true;
				}
				if (!bSteep && !bWater && S > 1.f)
				{
					Steep = P;
					bSteep = true;
				}
				if (!bWet && bWater)
				{
					Wet = P;
					bWet = true;
				}
			}
		}
		if (TestTrue(TEXT("ebener, trockener Platz ohne Navmesh gefunden"), bFlat))
		{
			FString Reason;
			TestTrue(FString::Printf(TEXT("eben, ohne Navmesh: Bauplatz (%s)"), *Reason),
				Engineering->CanPlaceArea(FVector2D(200.f, 200.f), Ground(Flat), 0.f, true, &Reason));
		}
		if (bSteep)
		{
			FString Reason;
			TestFalse(TEXT("steil, ohne Navmesh: kein Bauplatz"), Engineering->CanPlaceArea(FVector2D(300.f, 300.f), Ground(Steep), 0.f, true, &Reason));
			TestEqual(TEXT("steil: Grund"), Reason, FString(TEXT("zu steil")));
		}
		else
		{
			AddInfo(TEXT("kein steiler Hang ohne Navmesh auf der Karte - Teil uebersprungen"));
		}
		if (bWet)
		{
			FString Reason;
			TestFalse(TEXT("Wasser, ohne Navmesh: kein Bauplatz"), Engineering->CanPlaceArea(FVector2D(200.f, 200.f), Ground(Wet), 0.f, true, &Reason));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
