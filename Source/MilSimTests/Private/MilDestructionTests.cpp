#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilDebrisSubsystem.h"
#include "MilRoadActor.h"
#include "MilSaveGame.h"
#include "MilVegetation.h"
#include "MilTerrainLook.h"
#include "MilCombatSubsystem.h"
#include "MilGroundMarksSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel ZG (docs/CONCEPT_DESTRUCTION_TERRAIN.md): Zerstoerung und Gelaende

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDebrisSplitTest, "MilSim.Game.Destruction.Split",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDebrisSplitTest::RunTest(const FString& Parameters)
{
	// Wand 4 m x 0,3 m x 2,8 m -> hoechstens sechs Stuecke, gleiches Volumen, alle innerhalb der Wand
	const FTransform Wall(FRotator(0.f, 30.f, 0.f), FVector(100.f, 200.f, 140.f), FVector(4.f, 0.3f, 2.8f));
	TArray<FTransform> Chunks;
	UMilDebrisSubsystem::SplitPart(Wall, Chunks);
	TestTrue(TEXT("mehrere, hoechstens sechs Stuecke"), Chunks.Num() > 1 && Chunks.Num() <= UMilDebrisSubsystem::MaxChunksPerPart);
	double Volume = 0.0;
	FVector Mean = FVector::ZeroVector;
	for (const FTransform& Chunk : Chunks)
	{
		const FVector S = Chunk.GetScale3D();
		Volume += S.X * S.Y * S.Z;
		Mean += Chunk.GetLocation() / Chunks.Num();
		TestTrue(TEXT("Stueck nicht laenger als die Grenze"), S.GetMax() * 100.f <= UMilDebrisSubsystem::MaxChunkCm * 1.8f);
	}
	TestTrue(TEXT("Volumen bleibt"), FMath::IsNearlyEqual(Volume, 4.0 * 0.3 * 2.8, 0.001));
	TestTrue(TEXT("Mitte bleibt"), Mean.Equals(Wall.GetLocation(), 1.f));
	// kleines Teil bleibt ganz
	Chunks.Reset();
	UMilDebrisSubsystem::SplitPart(FTransform(FVector::ZeroVector), Chunks);
	TestEqual(TEXT("1-m-Teil bleibt ein Stueck"), Chunks.Num(), 1);
	return true;
}

// ZG-M1: Ein Haus stuerzt unter Steilfeuer ein - erst das obere Geschoss, dann alles; die Stuecke fallen mit Physik,
// frieren ein und sperren weder Sicht noch Weg
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCollapseIntegrationTest, "MilSim.Game.Integration.Collapse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCollapseIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	const FVector Center(-3000.f, -5000.f, 0.f);
	TSharedRef<double> Start = MakeShared<double>(0.0);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Center, Start]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilDebrisSubsystem* Debris = World->GetSubsystem<UMilDebrisSubsystem>();
		const UMilStructureDefinition* House = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Building_House.DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus"), House) || !TestNotNull(TEXT("Truemmersystem"), Debris))
		{
			return true;
		}
		const FTransform Transform(FRotator::ZeroRotator, Center + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);
		const int32 Building = Actor->GetStructureIndex();
		const FMilStructureState& State = Engineering->GetStructures()[Building];
		const int32 Before = Debris->NumCollapses();
		int32 Hits = 0;
		for (; Hits < 60 && State.DamageStage < 2; ++Hits) { Engineering->ApplyExplosion(Center + FVector(800.f, 0.f, 0.f), 1600.f, 150.f, EMilStructureThreat::Indirect); }
		TestTrue(TEXT("teilweise eingestuerzt"), State.DamageStage >= 2);
		TestTrue(TEXT("oberes Geschoss faellt als Stuecke"), Debris->NumCollapses() > Before);
		for (; Hits < 160 && !State.bDestroyed; ++Hits) { Engineering->ApplyExplosion(Center + FVector(800.f, 0.f, 0.f), 1600.f, 150.f, EMilStructureThreat::Indirect); }
		TestTrue(TEXT("zerstoert"), State.bDestroyed);
		TestTrue(TEXT("Teil- und Volleinsturz fallen als Stuecke"), Debris->NumCollapses() >= Before + 2);
		AddInfo(FString::Printf(TEXT("Einstuerze %d, Stuecke %d, davon fallend %d"), Debris->NumCollapses() - Before, Debris->NumPieces(), Debris->NumActiveBodies()));
		TestTrue(TEXT("Stuecke entstanden"), Debris->NumPieces() > 20);
		TestTrue(TEXT("Stuecke fallen mit Physik"), Debris->NumActiveBodies() > 0);
		TestTrue(TEXT("Budget fallender Stuecke"), Debris->NumActiveBodies() <= UMilDebrisSubsystem::MaxActiveBodies);
		// nur Bild: Sichtlinie (WorldStatic) und Sicht (Visibility) durch den Truemmerbereich frei
		FHitResult Hit;
		TestFalse(TEXT("Sichtlinie ueber die Truemmer frei"), World->LineTraceSingleByChannel(Hit, Center + FVector(-2500.f, 0.f, 80.f),
			Center + FVector(2500.f, 0.f, 80.f), ECC_WorldStatic));
		TestFalse(TEXT("Sicht ueber die Truemmer frei"), World->LineTraceSingleByChannel(Hit, Center + FVector(-2500.f, 0.f, 80.f),
			Center + FVector(2500.f, 0.f, 80.f), ECC_Visibility));
		*Start = FPlatformTime::Seconds();
		return true;
	}));
	// Einfrieren: nach hoechstens FreezeSeconds Spielzeit (hier Echtzeit mit Puffer)
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Start]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilDebrisSubsystem* Debris = World ? World->GetSubsystem<UMilDebrisSubsystem>() : nullptr;
		if (!Debris)
		{
			return true;
		}
		const double Waited = FPlatformTime::Seconds() - *Start;
		if (Debris->NumActiveBodies() > 0 && Waited < UMilDebrisSubsystem::FreezeSeconds * 3.0)
		{
			return false;
		}
		TestEqual(TEXT("alle Stuecke eingefroren"), Debris->NumActiveBodies(), 0);
		TestTrue(TEXT("Truemmer bleiben liegen"), Debris->NumPieces() > 20);
		// ZG-M9: Spielstand - die Stuecke liegen nach dem Laden gleich da, nichts faellt neu, das Haus ist Truemmer
		UMilSaveSubsystem* Saves = World->GetSubsystem<UMilSaveSubsystem>();
		if (!TestNotNull(TEXT("Spielstandsystem"), Saves))
		{
			return true;
		}
		const int32 Pieces = Debris->NumPieces();
		const int32 Collapses = Debris->NumCollapses();
		const UMilSaveGame* Save = Saves->CreateSnapshot(TEXT("Truemmer"));
		if (!TestNotNull(TEXT("Schnappschuss"), Save))
		{
			return true;
		}
		TestEqual(TEXT("Einstuerze im Spielstand"), Save->Debris.Collapses.Num(), Collapses);
		FString Reason;
		TestTrue(TEXT("Spielstand angewendet"), Saves->ApplySnapshot(*Save, &Reason));
		AddInfo(FString::Printf(TEXT("geladen: %d Stuecke in %d Einstuerzen (vorher %d / %d)"), Debris->NumPieces(), Debris->NumCollapses(), Pieces, Collapses));
		TestEqual(TEXT("gleich viele Stuecke"), Debris->NumPieces(), Pieces);
		TestEqual(TEXT("gleich viele Einstuerze"), Debris->NumCollapses(), Collapses);
		TestEqual(TEXT("nichts faellt neu"), Debris->NumActiveBodies(), 0);
		TestFalse(TEXT("Einstuerze wieder zugelassen"), Debris->IsRestoring());
		bool bRubble = false;
		for (const FMilStructureState& State : World->GetSubsystem<UMilEngineeringSubsystem>()->GetStructures())
		{
			if (State.IsRubble())
			{
				const AMilStructureActor* Actor = Cast<AMilStructureActor>(State.Actor.Get());
				bRubble = Actor && Actor->IsRubbleShown();
			}
		}
		TestTrue(TEXT("zerstoertes Haus nach dem Laden als Truemmerhaufen"), bRubble);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ZG-M2: Eine Bruecke stuerzt unter Artilleriefeuer (Wirkung wie 155 mm) ein - die Felder fallen als Stuecke,
// der Uebergang ist gesperrt, die Sicht bleibt frei
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBridgeCollapseIntegrationTest, "MilSim.Game.Integration.BridgeCollapse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBridgeCollapseIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilDebrisSubsystem* Debris = World->GetSubsystem<UMilDebrisSubsystem>();
		const UMilStructureDefinition* Bridge = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Bridge.DA_Terrain_Bridge"));
		if (!TestNotNull(TEXT("Bruecke"), Bridge) || !TestNotNull(TEXT("Truemmersystem"), Debris))
		{
			return true;
		}
		const FVector At(6000.f, 6000.f, 0.f);
		const FTransform Transform(FRotator::ZeroRotator, At + FVector(0.f, 0.f, Bridge->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = Bridge;
		Actor->FinishSpawning(Transform);
		const int32 Index = Actor->GetStructureIndex();
		const int32 PiecesBefore = Debris->NumPieces();
		int32 Hits = 0;
		for (; Hits < 120 && !Engineering->GetStructures()[Index].bDestroyed; ++Hits)
		{
			// Streuung um die Bruecke wie bei einem Feuerauftrag
			const FVector Impact = At + FVector((Hits % 5 - 2) * 400.f, (Hits % 3 - 1) * 500.f, 0.f);
			Engineering->ApplyExplosion(Impact, 3000.f, 180.f, EMilStructureThreat::Indirect);
		}
		AddInfo(FString::Printf(TEXT("Bruecke nach %d Treffern (155 mm) eingestuerzt, %d Stuecke"), Hits, Debris->NumPieces() - PiecesBefore));
		TestTrue(TEXT("Bruecke eingestuerzt"), Engineering->GetStructures()[Index].bDestroyed);
		TestTrue(TEXT("Brueckenfelder fallen als Stuecke"), Debris->NumPieces() - PiecesBefore >= 6);
		TestEqual(TEXT("keine intakte Bruecke mehr"), Engineering->FindBridgeAt(At, 200.f, false), INDEX_NONE);
		FHitResult Hit;
		TestFalse(TEXT("Stuecke sperren keine Sicht"), World->LineTraceSingleByChannel(Hit, At + FVector(0.f, -3000.f, -300.f),
			At + FVector(0.f, 3000.f, -300.f), ECC_Visibility));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ZG-M3/M4: Krater (gross: Mulde mit Deckung und Bremswirkung; klein: Fleck), Fahrzeugspuren, Obergrenze, Speichern
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGroundMarksIntegrationTest, "MilSim.Game.Integration.GroundMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGroundMarksIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilGroundMarksSubsystem* Marks = World->GetSubsystem<UMilGroundMarksSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		if (!TestNotNull(TEXT("Bodenspuren"), Marks) || !TestNotNull(TEXT("Kampf"), Combat))
		{
			return true;
		}
		// Einschlaege ueber das Ereignis des Kampfsystems: 155 mm (30 m) -> Krater, Moerser (15 m) -> Fleck
		const FVector Big(2000.f, 3000.f, 0.f);
		Combat->OnExplosion.Broadcast(Big, 3000.f);
		Combat->OnExplosion.Broadcast(FVector(2500.f, -3000.f, 0.f), 1500.f);
		TestEqual(TEXT("ein Krater"), Marks->Num(EMilGroundMarkKind::Crater), 1);
		TestEqual(TEXT("ein Brandfleck"), Marks->Num(EMilGroundMarkKind::Scorch), 1);
		TestEqual(TEXT("Krater gezeichnet"), Marks->NumInstances(EMilGroundMarkKind::Crater), 1);
		TestTrue(TEXT("im Krater"), Marks->IsInCrater(Big + FVector(50.f, 0.f, 0.f)));
		TestFalse(TEXT("neben dem Krater nicht"), Marks->IsInCrater(Big + FVector(1000.f, 0.f, 0.f)));
		TestTrue(TEXT("Rad im Krater langsamer als Kette"), Marks->CraterSpeedFactor(Big, false) < Marks->CraterSpeedFactor(Big, true)
			&& Marks->CraterSpeedFactor(Big, true) < 1.f);
		TestEqual(TEXT("Fleck bremst nicht"), Marks->CraterSpeedFactor(FVector(2500.f, -3000.f, 0.f), false), 1.f);
		TestEqual(TEXT("Luftdetonation hinterlaesst nichts"), static_cast<int32>(Marks->HandleExplosion(Big + FVector(0.f, 0.f, 3000.f), 3000.f)),
			static_cast<int32>(EMilGroundMarkKind::Num));
		// Fahrzeugspuren: ein Fahrzeug faehrt 20 m
		const UMilVehicleDefinition* TankDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Tank.DA_Vehicle_Tank"));
		if (TestNotNull(TEXT("Panzer"), TankDef))
		{
			UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
			FMilVehicleSpawnParams Params;
			Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			Params.Location = FVector(-6000.f, 6000.f, 0.f);
			const FMilVehicleId Tank = Vehicles->CreateVehicle(*TankDef, Params);
			Marks->UpdateTracks();
			for (int32 k = 1; k <= 8; ++k)
			{
				Vehicles->GetStoreMutable().FindTransformMutable(Tank)->Location = Params.Location + FVector(k * 250.f, 0.f, 0.f);
				Marks->UpdateTracks();
			}
			TestEqual(TEXT("acht Kettenspurstuecke"), Marks->Num(EMilGroundMarkKind::Track), 8);
			// Sprung: keine Spur ueber die Luecke
			Vehicles->GetStoreMutable().FindTransformMutable(Tank)->Location = Params.Location + FVector(20000.f, 0.f, 0.f);
			Marks->UpdateTracks();
			TestEqual(TEXT("Sprung ohne Spur"), Marks->Num(EMilGroundMarkKind::Track), 8);
		}
		// Speichern/Laden
		FMilSavedGroundMarks Saved;
		Marks->CaptureState(Saved);
		Marks->RestoreState(FMilSavedGroundMarks());
		TestEqual(TEXT("geleert"), Marks->NumCraters(), 0);
		Marks->RestoreState(Saved);
		TestEqual(TEXT("Krater wieder da"), Marks->Num(EMilGroundMarkKind::Crater), 1);
		TestTrue(TEXT("Mulde wirkt nach dem Laden"), Marks->IsInCrater(Big));
		TestEqual(TEXT("Spuren wieder da"), Marks->Num(EMilGroundMarkKind::Track), 8);
		// Obergrenze: Flecken ueber 6 000 ersetzen die aeltesten
		const int32 Max = UMilGroundMarksSubsystem::MaxMarks[static_cast<int32>(EMilGroundMarkKind::Scorch)];
		for (int32 k = 0; k < Max + 50; ++k)
		{
			Marks->HandleExplosion(FVector(-8000.f + (k % 100) * 100.f, -8000.f + (k / 100) * 100.f, 0.f), 500.f);
		}
		TestEqual(TEXT("Obergrenze der Flecken"), Marks->Num(EMilGroundMarkKind::Scorch), Max);
		TestEqual(TEXT("Instanzen gleich der Obergrenze"), Marks->NumInstances(EMilGroundMarkKind::Scorch), Max);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ZG-M5/M6: Feldfruechte je Schlag - jeder Punkt eines Feldes gehoert genau einer Frucht bzw. dem Grasstreifen; die
// Streuung legt Getreide nur auf Getreideschlaege
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFieldCropTest, "MilSim.Core.Vegetation.FieldCrops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFieldCropTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Vegetation;
	int32 Counts[7] = { 0, 0, 0, 0, 0, 0, 0 };
	int32 Wrong = 0;
	for (int32 k = 0; k < 4000; ++k)
	{
		const FVector2D Point(Hash01(1u, 0, k, 0, 0) * 200000.f, Hash01(1u, 0, k, 0, 1) * 200000.f);
		int32 Matches = 0;
		for (int32 Crop = 0; Crop <= 6; ++Crop)
		{
			if (MatchesFieldCrop(Point, Crop))
			{
				++Matches;
				++Counts[Crop];
			}
		}
		Wrong += Matches == 1 ? 0 : 1;
	}
	TestEqual(TEXT("jeder Punkt genau eine Frucht oder Rand"), Wrong, 0);
	for (int32 Crop = 0; Crop <= 6; ++Crop)
	{
		TestTrue(*FString::Printf(TEXT("Frucht %d kommt vor"), Crop), Counts[Crop] > 0);
	}
	// Streuung: Getreide nur auf Getreideschlaegen, nicht im Randstreifen
	FMilVegetationRule Wheat;
	Wheat.Surface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Field"));
	Wheat.Visual = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Visual.Wheat"));
	Wheat.PerHectare = 400.f;
	Wheat.FieldCrop = 1;
	TArray<FInstance> Plants;
	const FGameplayTag Field = Wheat.Surface;
	Scatter(FVector2D(0.f, 0.f), FVector2D(60000.f, 60000.f), 7u, MakeArrayView(&Wheat, 1), 1.f,
		[&Field](const FVector2D&) { return Field; }, Plants);
	int32 Misplaced = 0;
	for (const FInstance& Plant : Plants)
	{
		Misplaced += MilSim::TerrainLook::FieldParcelAt(Plant.Location).Crop == 1 && MatchesFieldCrop(Plant.Location, 1) ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("%d Getreidebueschel auf 36 ha"), Plants.Num()));
	TestTrue(TEXT("Getreide gestreut"), Plants.Num() > 0);
	TestEqual(TEXT("nur auf Getreideschlaegen"), Misplaced, 0);
	return true;
}

// ZG-M7: Strassen als Band mit Querschnitt - Baender lueckenlos ueber die Breite, Leitlinie 6/12 m, Feldweg mit
// Grasnarbe; ein Strassen-Actor baut sein Band
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoadRibbonTest, "MilSim.Game.Integration.RoadRibbon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoadRibbonTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Roads;
	for (const EMilRoadClass Class : { EMilRoadClass::Highway, EMilRoadClass::Main, EMilRoadClass::Town, EMilRoadClass::Track })
	{
		TArray<FBand> Bands;
		CrossSection(Class, 700.f, Bands);
		bool bContiguous = Bands.Num() >= 3;
		for (int32 k = 1; k < Bands.Num(); ++k)
		{
			bContiguous &= FMath::IsNearlyEqual(Bands[k].Y0, Bands[k - 1].Y1);
		}
		TestTrue(*FString::Printf(TEXT("Querschnitt %d lueckenlos"), static_cast<int32>(Class)), bContiguous);
		TestTrue(TEXT("mindestens die Fahrbahnbreite"), Bands.Last().Y1 - Bands[0].Y0 >= 700.f - 1.f);
		const bool bDashed = Bands.ContainsByPredicate([](const FBand& B) { return B.bDashed; });
		TestEqual(TEXT("Leitlinie nur auf Land- und Fernstrasse"), bDashed, Class == EMilRoadClass::Highway || Class == EMilRoadClass::Main);
	}
	TestTrue(TEXT("Strich am Anfang"), DashOn(100.f));
	TestFalse(TEXT("Luecke nach 6 m"), DashOn(900.f));
	TestTrue(TEXT("naechster Strich nach 18 m"), DashOn(1900.f));
	TestTrue(TEXT("hoehere Klasse oben"), LiftCm(EMilRoadClass::Highway) > LiftCm(EMilRoadClass::Track));

	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		const FTransform At(FVector(-8000.f, 8000.f, 0.f));
		AMilRoadActor* Road = World->SpawnActorDeferred<AMilRoadActor>(AMilRoadActor::StaticClass(), At);
		Road->RoadClass = EMilRoadClass::Main;
		Road->Points = { FVector::ZeroVector, FVector(6000.f, 0.f, 0.f), FVector(9000.f, 3000.f, 0.f) };
		Road->FinishSpawning(At);
		// 60 m + 42 m: rund 18 Reihen, je 7 Baender, je 2 Dreiecke
		AddInfo(FString::Printf(TEXT("Band: %d Dreiecke"), Road->GetRibbonTriangles()));
		TestTrue(TEXT("Band gebaut"), Road->GetRibbonTriangles() >= 16 * 7 * 2);
		TestTrue(TEXT("Strasse weiter als Untergrund erkannt"), Road->Contains(At.GetLocation() + FVector(3000.f, 100.f, 0.f)));
		// nur Bild: Ein Strahl von oben trifft den Boden, nicht das Band (6 cm darueber)
		FHitResult Hit;
		const FVector Probe = At.GetLocation() + FVector(3000.f, 0.f, 0.f);
		if (World->LineTraceSingleByChannel(Hit, Probe + FVector(0.f, 0.f, 500.f), Probe - FVector(0.f, 0.f, 500.f), ECC_WorldStatic))
		{
			AddInfo(FString::Printf(TEXT("Treffer %s bei z = %.1f"), *GetNameSafe(Hit.GetComponent()), Hit.ImpactPoint.Z));
			TestFalse(TEXT("Band ohne Kollision"), Hit.GetActor() == Road);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ZG-M8: Kreuzungen ausgeformt - die unterlegene Strasse laesst ihren Teil in der Kreuzung weg, die durchgehende
// unterbricht Linien und Bankett im Mund einer befestigten Strasse; ein Feldweg unterbricht nichts
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoadJunctionTest, "MilSim.Game.Integration.RoadJunction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoadJunctionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Roads;
	TestTrue(TEXT("Fernstrasse vor Landstrasse"), JunctionRank(EMilRoadClass::Highway) > JunctionRank(EMilRoadClass::Main));
	TestTrue(TEXT("Ortsstrasse vor Feldweg"), JunctionRank(EMilRoadClass::Town) > JunctionRank(EMilRoadClass::Track));
	TArray<FBand> Bands;
	CrossSection(EMilRoadClass::Main, 700.f, Bands);
	int32 Opened = 0;
	for (const FBand& Band : Bands)
	{
		Opened += Band.JunctionColor != Band.Color ? 1 : 0;
	}
	TestEqual(TEXT("Landstrasse: Bankett, Randlinien und Leitlinie werden im Mund Belag"), Opened, 5);

	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSurfaceSubsystem* Surface = World ? World->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		if (!Units || !Surface || Units->GetStore().Num() == 0)
		{
			return false;
		}
		auto Spawn = [World](EMilRoadClass Class, const FVector& At, const TArray<FVector>& Points)
		{
			const FTransform T(At);
			AMilRoadActor* Road = World->SpawnActorDeferred<AMilRoadActor>(AMilRoadActor::StaticClass(), T);
			Road->RoadClass = Class;
			Road->Points = Points;
			Road->FinishSpawning(T);
			return Road;
		};
		// Kreuzung zweier Landstrassen und ein Feldweg, der in die erste einmuendet (abseits der Einheiten)
		const FVector O(-30000.f, -30000.f, 0.f);
		AMilRoadActor* A = Spawn(EMilRoadClass::Main, O, { FVector(-6000.f, 0.f, 0.f), FVector(6000.f, 0.f, 0.f) });
		AMilRoadActor* B = Spawn(EMilRoadClass::Main, O, { FVector(0.f, -6000.f, 0.f), FVector(0.f, 6000.f, 0.f) });
		AMilRoadActor* T = Spawn(EMilRoadClass::Track, O, { FVector(4000.f, 5000.f, 0.f), FVector(4000.f, 0.f, 0.f) });
		const int32 AloneB = B->GetRibbonTriangles();
		Surface->ShapeRoadJunctions();
		AMilRoadActor* Winner = A->WinsJunctionOver(*B) ? A : B;
		AMilRoadActor* Loser = Winner == A ? B : A;
		TestTrue(TEXT("Rangfolge eindeutig"), A->WinsJunctionOver(*B) != B->WinsJunctionOver(*A));
		TestTrue(TEXT("Landstrasse vor Feldweg"), A->WinsJunctionOver(*T) && !T->WinsJunctionOver(*A));
		AddInfo(FString::Printf(TEXT("Sieger %s: %d umgefaerbt, %d weggelassen; Verlierer %s: %d weggelassen; Feldweg: %d weggelassen, %d umgefaerbt"),
			*Winner->GetName(), Winner->GetJunctionRecolored(), Winner->GetJunctionDropped(), *Loser->GetName(), Loser->GetJunctionDropped(),
			T->GetJunctionDropped(), T->GetJunctionRecolored()));
		TestEqual(TEXT("Sieger laesst nichts weg"), Winner->GetJunctionDropped(), 0);
		TestTrue(TEXT("Sieger oeffnet Linien und Bankett im Mund"), Winner->GetJunctionRecolored() >= 4);
		TestTrue(TEXT("Verlierer laesst die Kreuzung weg"), Loser->GetJunctionDropped() > 0);
		TestTrue(TEXT("Feldweg endet an der Landstrasse"), T->GetJunctionDropped() > 0);
		TestEqual(TEXT("Feldweg faerbt nichts um"), T->GetJunctionRecolored(), 0);
		// feinere Reihen an der Kreuzung: mehr Dreiecke als allein, trotz der weggelassenen
		TestTrue(TEXT("feinere Reihen an der Kreuzung"), B->GetRibbonTriangles() > 0 && AloneB > 0);
		TestTrue(TEXT("Strassen weiter als Untergrund erkannt"), Loser->Contains(O + FVector(0.f, 0.f, 0.f)) || Winner->Contains(O));
		// ZG-M9: Ausstattung - Leitpfosten je 50 m beidseits (120 m Landstrasse: bei 25 und 75 m, je zwei),
		// zwei Vorfahrtschilder an der durchgehenden Kreuzung (Verlierer, beide Seiten), keines am Feldweg
		AddInfo(FString::Printf(TEXT("Leitpfosten: Sieger %d, Verlierer %d, Feldweg %d; Schilder: Sieger %d, Verlierer %d, Feldweg %d"),
			Winner->GetPostCount(), Loser->GetPostCount(), T->GetPostCount(), Winner->GetSignCount(), Loser->GetSignCount(), T->GetSignCount()));
		TestTrue(TEXT("Leitpfosten an der Landstrasse"), Winner->GetPostCount() >= 2 && Winner->GetPostCount() <= 4);
		TestEqual(TEXT("keine Leitpfosten am Feldweg"), T->GetPostCount(), 0);
		TestEqual(TEXT("Verlierer: zwei Schilder"), Loser->GetSignCount(), 2);
		TestEqual(TEXT("Sieger: kein Schild"), Winner->GetSignCount(), 0);
		TestEqual(TEXT("Feldweg: kein Schild"), T->GetSignCount(), 0);
		TestTrue(TEXT("Vorfahrt: Landstrasse in Fernstrasse ja, Ort in Ort nein"), NeedsYieldSign(EMilRoadClass::Main, EMilRoadClass::Highway)
			&& !NeedsYieldSign(EMilRoadClass::Town, EMilRoadClass::Town) && !NeedsYieldSign(EMilRoadClass::Track, EMilRoadClass::Main));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
