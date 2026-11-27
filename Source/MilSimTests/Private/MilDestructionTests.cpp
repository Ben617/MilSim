#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilDebrisSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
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

#endif
